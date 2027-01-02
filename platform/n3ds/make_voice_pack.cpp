// Packs recordings of the game's lines into voice.pack, which goes to 3ds/pm2x/.
//
//   g++ -O2 -std=gnu++20 make_voice_pack.cpp n3ds_voice.cpp -lopus -o make_voice_pack
//   (with the package libopus-dev)
//   make_voice_pack list.tsv voice.pack [bits a second, 16000 if left out]
//
// Each line of list.tsv: the Japanese line as the game shows it (Shift-JIS), a tab, and
// a WAV file (one channel, 16 bits, 24000 samples a second). Lines with the daughter's
// name or changing numbers are better left out: the small voice reads those.
// The pack: "PMVO", the count, then key, place and size of each, sorted; then the
// sound as Opus packets of 60 ms, each after its size (2 bytes).
#include "n3ds_voice.hpp"

#include <opus/opus.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    if (argc != 3 && argc != 4) { std::cerr << "usage: make_voice_pack list.tsv voice.pack [bits]\n"; return 1; }
    int error = 0, before = 0;
    OpusEncoder* encoder = opus_encoder_create(24000, 1, OPUS_APPLICATION_VOIP, &error);
    if (!encoder) { std::cerr << opus_strerror(error) << "\n"; return 1; }
    opus_encoder_ctl(encoder, OPUS_SET_BITRATE(argc == 4 ? std::stoi(argv[3]) : 16000));
    opus_encoder_ctl(encoder, OPUS_SET_SIGNAL(OPUS_SIGNAL_VOICE));
    opus_encoder_ctl(encoder, OPUS_SET_COMPLEXITY(10));
    opus_encoder_ctl(encoder, OPUS_SET_EXPERT_FRAME_DURATION(OPUS_FRAMESIZE_60_MS));
    opus_encoder_ctl(encoder, OPUS_GET_LOOKAHEAD(&before)); // the sound comes out this much later
    constexpr std::size_t kFrame = 1440;
    std::map<std::uint64_t, std::string> sounds;
    std::ifstream list(argv[1], std::ios::binary);
    for (std::string line; std::getline(list, line);) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        const auto tab = line.find('\t');
        if (tab == std::string::npos) continue;
        std::ifstream file(line.substr(tab + 1), std::ios::binary);
        const std::string wav((std::istreambuf_iterator<char>(file)), {});
        std::size_t at = 12;
        std::uint32_t size = 0, rate = 0;
        std::uint16_t channels = 0, bits = 0;
        for (; at + 8 <= wav.size(); at += 8 + size + (size & 1)) {
            std::memcpy(&size, wav.data() + at + 4, 4);
            if (wav.compare(at, 4, "fmt ") == 0 && at + 24 <= wav.size()) {
                std::memcpy(&channels, wav.data() + at + 10, 2);
                std::memcpy(&rate, wav.data() + at + 12, 4);
                std::memcpy(&bits, wav.data() + at + 22, 2);
            }
            if (wav.compare(at, 4, "data") == 0) break;
        }
        if (at + 8 > wav.size() || channels != 1 || bits != 16 || rate != 24000) {
            std::cerr << "not a 24000 Hz, 16-bit, one-channel WAV: " << line.substr(tab + 1) << "\n";
            return 1;
        }
        at += 8;
        const std::size_t count = std::min<std::size_t>(size, wav.size() - at) / 2;
        std::vector<std::int16_t> sound((count + before + kFrame - 1) / kFrame * kFrame);
        std::memcpy(sound.data(), wav.data() + at, count * 2);
        std::string packed;
        opus_encoder_ctl(encoder, OPUS_RESET_STATE);
        for (std::size_t i = 0; i < sound.size(); i += kFrame) {
            unsigned char packet[1500];
            const int length = opus_encode(encoder, sound.data() + i, kFrame, packet, sizeof packet);
            if (length <= 0) { std::cerr << opus_strerror(length) << "\n"; return 1; }
            packed += static_cast<char>(length & 255);
            packed += static_cast<char>(length >> 8);
            packed.append(reinterpret_cast<const char*>(packet), length);
        }
        sounds.try_emplace(n3dsVoiceKey(line.substr(0, tab)), std::move(packed));
    }
    std::ofstream out(argv[2], std::ios::binary);
    const auto count = static_cast<std::uint32_t>(sounds.size());
    out.write("PMVO", 4);
    out.write(reinterpret_cast<const char*>(&count), 4);
    std::uint32_t place = 8 + count * 16;
    for (const auto& [key, sound] : sounds) {
        const auto size = static_cast<std::uint32_t>(sound.size());
        out.write(reinterpret_cast<const char*>(&key), 8);
        out.write(reinterpret_cast<const char*>(&place), 4);
        out.write(reinterpret_cast<const char*>(&size), 4);
        place += size;
    }
    for (const auto& [key, sound] : sounds) out.write(sound.data(), sound.size());
    std::cout << count << " recordings, " << place / 1000000 << " MB\n";
}
