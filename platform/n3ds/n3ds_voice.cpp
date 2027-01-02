#include "n3ds_voice.hpp"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <deque>

#ifdef __3DS__
#include <3ds.h>
#include "n3ds_voice_speech.hpp"
extern "C" const std::uint8_t gVoiceWordData[], gVoiceWordDataEnd[], gVoiceSoundData[], gVoiceSoundDataEnd[];
bool n3dsSoundUp();
#endif

namespace {
std::string gSetting, gLastSaid;
bool gOn = true;

bool mark(unsigned char second) { // in row 81: what make_voice_pack.py leaves out too
    return std::strchr("\x75\x76\x77\x78\x43\x44\x41\x42\x45\x49\x48\x40\x67\x68", second) != nullptr;
}
} // namespace

unsigned long long n3dsVoiceKey(const std::string& line) {
    std::uint64_t key = 0xcbf29ce484222325ull;
    const auto add = [&](char c) { key = (key ^ static_cast<unsigned char>(c)) * 0x100000001b3ull; };
    for (std::size_t i = 0; i < line.size(); ++i) {
        const auto c = static_cast<unsigned char>(line[i]);
        if (((c >= 0x81 && c <= 0x9f) || c >= 0xe0) && i + 1 < line.size()) {
            const char second = line[++i];
            if (c == 0x81 && mark(static_cast<unsigned char>(second))) continue;
            add(line[i - 1]);
            add(second);
        } else if (c > ' ' && !std::strchr("!?,.", c)) add(line[i]);
    }
    return key;
}
bool n3dsVoiceOn() { return gOn; }
std::string n3dsVoiceLastSaid() { return gLastSaid; }

#ifdef __3DS__
namespace {
constexpr int kRate = 24000, kBlock = 1200, kBlocks = 12, kChannel = 2; // 50 ms each
struct Recording { std::uint64_t key; std::uint32_t at, size; };
std::vector<Recording> gPack;
FILE* gPackFile = nullptr;

LightLock gLock;
LightEvent gWork;
std::deque<std::string> gWaiting;   // under gLock
volatile unsigned gTurn = 0;        // changes when the speaker has to stop
volatile bool gEnd = false;
Thread gThread = nullptr;
bool gReady = false;

ndspWaveBuf gWave[kBlocks];
std::int16_t* gSound = nullptr;
int gBlock = 0, gFilled = 0;

bool free(const ndspWaveBuf& wave) { return wave.status == NDSP_WBUF_DONE || wave.status == NDSP_WBUF_FREE; }
void music(float loud) { // the music steps back while someone speaks
    float mix[12]{loud, loud};
    ndspChnSetMix(0, mix);
}
bool send(unsigned turn) { // the block that is being filled
    if (gFilled == 0) return true;
    auto& wave = gWave[gBlock];
    wave.nsamples = gFilled;
    DSP_FlushDataCache(wave.data_pcm16, gFilled * 2);
    ndspChnWaveBufAdd(kChannel, &wave);
    gFilled = 0;
    gBlock = (gBlock + 1) % kBlocks;
    return turn == gTurn;
}
bool play(unsigned turn, const std::int16_t* samples, int count) {
    while (count > 0) {
        if (gFilled == 0)
            while (!free(gWave[gBlock])) {
                if (turn != gTurn || gEnd) return false;
                svcSleepThread(8000000);
            }
        const int now = std::min(count, kBlock - gFilled);
        std::memcpy(gSound + gBlock * kBlock + gFilled, samples, now * 2);
        gFilled += now;
        samples += now;
        count -= now;
        if (gFilled == kBlock && !send(turn)) return false;
    }
    return turn == gTurn && !gEnd;
}
bool pause(unsigned turn, int samples) {
    static const std::int16_t silence[240]{};
    for (; samples > 0; samples -= 240) if (!play(turn, silence, std::min(samples, 240))) return false;
    return true;
}
// A recording: 4 bits a sample (IMA ADPCM), straight from the SD card.
bool recording(unsigned turn, const std::string& line) {
    const auto key = n3dsVoiceKey(line);
    const auto it = std::lower_bound(gPack.begin(), gPack.end(), key,
                                     [](const Recording& r, std::uint64_t k) { return r.key < k; });
    if (it == gPack.end() || it->key != key || std::fseek(gPackFile, it->at, SEEK_SET) != 0) return false;
    static constexpr std::int16_t steps[89]{7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41,
        45, 50, 55, 60, 66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408,
        449, 494, 544, 598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749,
        3024, 3327, 3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
        15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767};
    static constexpr int moves[8]{-1, -1, -1, -1, 2, 4, 6, 8};
    static std::uint8_t packed[4096];
    std::int16_t out[256];
    int value = 0, index = 0, filled = 0;
    for (std::uint32_t left = it->size; left > 0;) {
        const auto got = std::fread(packed, 1, std::min<std::uint32_t>(left, sizeof packed), gPackFile);
        if (got == 0) break;
        left -= got;
        for (std::size_t i = 0; i < got * 2; ++i) {
            const int code = i & 1 ? packed[i / 2] >> 4 : packed[i / 2] & 15, step = steps[index];
            int change = step >> 3;
            if (code & 1) change += step >> 2;
            if (code & 2) change += step >> 1;
            if (code & 4) change += step;
            value = std::clamp(code & 8 ? value - change : value + change, -32768, 32767);
            index = std::clamp(index + moves[code & 7], 0, 88);
            out[filled++] = static_cast<std::int16_t>(value);
            if (filled == 256) { if (!play(turn, out, filled)) return true; filled = 0; }
        }
    }
    play(turn, out, filled);
    return true;
}
void speaker(void*) {
    bool small = false, tried = false, loud = true;
    while (!gEnd) {
        LightLock_Lock(&gLock);
        const bool none = gWaiting.empty();
        const unsigned turn = gTurn;
        std::string line;
        if (!none) { line = std::move(gWaiting.front()); gWaiting.pop_front(); }
        LightLock_Unlock(&gLock);
        if (none) {
            bool playing = false;
            for (const auto& wave : gWave) playing |= !free(wave);
            if (playing) { svcSleepThread(30000000); continue; }
            if (!loud) { music(1.0F); loud = true; }
            LightEvent_Wait(&gWork);
            continue;
        }
        if (loud) { music(0.5F); loud = false; }
        if (!recording(turn, line)) {
            if (!tried) {
                tried = true;
                small = voiceSpeechOpen(gVoiceWordData, gVoiceWordDataEnd - gVoiceWordData,
                                        gVoiceSoundData, gVoiceSoundDataEnd - gVoiceSoundData);
                if (!small) std::fprintf(stderr, "voice: the small voice did not start\n");
            }
            if (small)
                for (const auto& piece : voicePieces(line)) {
                    if (turn != gTurn || gEnd) break;
                    const u64 begun = osGetTime();
                    int samples = 0;
                    u64 first = 0;
                    voiceSpeechSay(piece, [&](const std::int16_t* data, int count) {
                        if (samples == 0) first = osGetTime();
                        samples += count;
                        return play(turn, data, count);
                    });
                    static int notes = 0; // how fast it is, for log.txt
                    if (samples && ++notes <= 12)
                        std::fprintf(stderr, "voice: %d ms of sound, first after %d ms\n",
                                     samples * 1000 / kRate, int(first - begun));
                }
        }
        if (turn == gTurn) { pause(turn, kRate / 5); send(turn); }
        if (turn != gTurn) { // told to stop: throw away what is not heard yet
            ndspChnWaveBufClear(kChannel);
            for (auto& wave : gWave) wave.status = NDSP_WBUF_DONE;
            gFilled = 0;
        }
    }
    music(1.0F);
}
bool begin() {
    if (gReady) return gThread != nullptr;
    if (!n3dsSoundUp()) return false;
    gReady = true;
    gSound = static_cast<std::int16_t*>(linearAlloc(kBlocks * kBlock * 2));
    if (!gSound) return false;
    for (int i = 0; i < kBlocks; ++i) {
        gWave[i] = {};
        gWave[i].data_pcm16 = gSound + i * kBlock;
        gWave[i].status = NDSP_WBUF_DONE;
    }
    ndspChnReset(kChannel);
    ndspChnSetInterp(kChannel, NDSP_INTERP_POLYPHASE);
    ndspChnSetRate(kChannel, float(kRate));
    ndspChnSetFormat(kChannel, NDSP_FORMAT_MONO_PCM16);
    float mix[12]{0.9F, 0.9F};
    ndspChnSetMix(kChannel, mix);
    LightLock_Init(&gLock);
    LightEvent_Init(&gWork, RESET_ONESHOT);
    gEnd = false;
    // The extra core also makes the music, which goes first.
    for (const int core : {2, -2}) {
        gThread = threadCreate(speaker, nullptr, 192 * 1024, 0x3A, core, false);
        if (gThread) break;
    }
    return gThread != nullptr;
}
} // namespace

void n3dsVoiceOpen(const std::string& folder) {
    gSetting = folder + "/voice.txt";
    if (FILE* file = std::fopen(gSetting.c_str(), "r")) {
        char text[8]{};
        std::fread(text, 1, 7, file);
        std::fclose(file);
        gOn = std::strncmp(text, "off", 3) != 0;
    }
    gPackFile = std::fopen((folder + "/voice.pack").c_str(), "rb");
    std::uint32_t head[2]{};
    if (gPackFile && std::fread(head, 4, 2, gPackFile) == 2 && std::memcmp(head, "PMVP", 4) == 0 && head[1] < 100000) {
        gPack.resize(head[1]);
        if (std::fread(gPack.data(), sizeof(Recording), head[1], gPackFile) != head[1]) gPack.clear();
    }
    std::fprintf(stderr, "voice: %s, %u recordings\n", gOn ? "on" : "off", unsigned(gPack.size()));
}
void n3dsVoiceSay(const std::vector<std::string>& lines, VoiceWhen when) {
    if (!gOn || lines.empty() || !begin()) return;
    LightLock_Lock(&gLock);
    if (when == VoiceWhen::Now) gTurn = gTurn + 1;
    if (when != VoiceWhen::After) gWaiting.clear();
    gWaiting.insert(gWaiting.end(), lines.begin(), lines.end());
    LightLock_Unlock(&gLock);
    LightEvent_Signal(&gWork);
}
void n3dsVoiceQuiet() {
    if (!gThread) return;
    LightLock_Lock(&gLock);
    gTurn = gTurn + 1;
    gWaiting.clear();
    LightLock_Unlock(&gLock);
    LightEvent_Signal(&gWork);
}
void n3dsVoiceClose() {
    if (gThread) {
        gEnd = true;
        gTurn = gTurn + 1;
        LightEvent_Signal(&gWork);
        threadJoin(gThread, U64_MAX);
        threadFree(gThread);
        gThread = nullptr;
        ndspChnWaveBufClear(kChannel);
    }
    if (gSound) linearFree(gSound);
    gSound = nullptr;
    gReady = false;
}
#else
void n3dsVoiceOpen(const std::string&) {}
void n3dsVoiceClose() {}
void n3dsVoiceQuiet() {}
void n3dsVoiceSay(const std::vector<std::string>& lines, VoiceWhen when) {
    if (!gOn || lines.empty()) return;
    if (when != VoiceWhen::After) gLastSaid.clear();
    for (const auto& line : lines) gLastSaid += (gLastSaid.empty() ? "" : "|") + line;
}
#endif
void n3dsVoiceSwitch() {
    gOn = !gOn;
    if (!gOn) n3dsVoiceQuiet();
    if (gSetting.empty()) return;
    if (FILE* file = std::fopen(gSetting.c_str(), "w")) {
        std::fputs(gOn ? "on\n" : "off\n", file);
        std::fclose(file);
    }
}
