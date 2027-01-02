// Packs recordings of the game's lines into voice.pack, which goes to 3ds/pm2x/.
//
//   g++ -O2 -std=gnu++20 make_voice_pack.cpp n3ds_voice.cpp -o make_voice_pack
//   make_voice_pack list.tsv voice.pack
//
// Each line of list.tsv: the Japanese line as the game shows it (Shift-JIS), a tab, and
// a WAV file (one channel, 16 bits, 24000 samples a second). Lines with the daughter's
// name or changing numbers are better left out: the small voice reads those.
// The pack: "PMVP", the count, then key, place and size of each, sorted; then 4-bit sound.
#include "n3ds_voice.hpp"

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <iostream>
#include <iterator>
#include <map>

int main(int argc, char** argv) {
    if (argc != 3) { std::cerr << "usage: make_voice_pack list.tsv voice.pack\n"; return 1; }
    constexpr int moves[8]{-1, -1, -1, -1, 2, 4, 6, 8};
    int steps[89];
    for (int i = 0, known[]{7, 8, 9, 10, 11, 12, 13, 14, 16, 17, 19, 21, 23, 25, 28, 31, 34, 37, 41, 45, 50, 55, 60,
        66, 73, 80, 88, 97, 107, 118, 130, 143, 157, 173, 190, 209, 230, 253, 279, 307, 337, 371, 408, 449, 494, 544,
        598, 658, 724, 796, 876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066, 2272, 2499, 2749, 3024, 3327,
        3660, 4026, 4428, 4871, 5358, 5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899, 15289, 16818,
        18500, 20350, 22385, 24623, 27086, 29794, 32767}; i < 89; ++i) steps[i] = known[i];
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
        std::string packed;
        int value = 0, index = 0, low = 0;
        for (std::size_t i = 0; i < count; ++i) {
            std::int16_t wanted;
            std::memcpy(&wanted, wav.data() + at + i * 2, 2);
            const int step = steps[index];
            int off = wanted - value, code = 0, change = step >> 3;
            if (off < 0) { code = 8; off = -off; }
            if (off >= step) { code |= 4; off -= step; change += step; }
            if (off >= step >> 1) { code |= 2; off -= step >> 1; change += step >> 1; }
            if (off >= step >> 2) { code |= 1; change += step >> 2; }
            value = std::clamp(code & 8 ? value - change : value + change, -32768, 32767);
            index = std::clamp(index + moves[code & 7], 0, 88);
            if (i & 1) packed += static_cast<char>(low | code << 4); else low = code;
        }
        if (count & 1) packed += static_cast<char>(low);
        sounds.try_emplace(n3dsVoiceKey(line.substr(0, tab)), std::move(packed));
    }
    std::ofstream out(argv[2], std::ios::binary);
    const auto count = static_cast<std::uint32_t>(sounds.size());
    out.write("PMVP", 4);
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
