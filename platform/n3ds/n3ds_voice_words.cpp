#include "n3ds_voice_words.hpp"

#include <algorithm>
#include <climits>
#include <cstring>

bool VoiceWords::open(const std::uint8_t* data, std::size_t size) {
    static_assert(sizeof(Entry) == 16);
    if (size < 16 || std::memcmp(data, "PMVD", 4) != 0) return false;
    std::uint32_t pool;
    std::memcpy(&count_, data + 4, 4);
    std::memcpy(&rights_, data + 8, 2);
    std::memcpy(&lefts_, data + 10, 2);
    std::memcpy(&pool, data + 12, 4);
    const std::size_t table = count_ * sizeof(Entry), costs = std::size_t(rights_) * lefts_ * 2;
    if (count_ < 3 || size != 16 + table + costs + pool) return false;
    entries_ = reinterpret_cast<const Entry*>(data + 16);
    matrix_ = reinterpret_cast<const std::int16_t*>(data + 16 + table);
    pool_ = reinterpret_cast<const char*>(data + 16 + table + costs);
    return true;
}

std::vector<std::string> VoiceWords::split(const std::string& text) const {
    struct Node { const Entry* entry; int begin, end, previous, total; };
    std::vector<Node> nodes{{nullptr, 0, 0, -1, 0}};
    std::vector<std::vector<int>> ending(text.size() + 1);
    ending[0].push_back(0);
    const auto letter = [&](std::size_t at) -> std::size_t {
        const auto c = static_cast<unsigned char>(text[at]);
        return std::min<std::size_t>(c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4, text.size() - at);
    };
    const auto katakana = [&](std::size_t at) { // U+30A1 to U+30FC
        if (at + 3 > text.size() || static_cast<unsigned char>(text[at]) != 0xe3) return false;
        const int b = static_cast<unsigned char>(text[at + 1]), c = static_cast<unsigned char>(text[at + 2]);
        return (b == 0x82 && c >= 0xa1) || (b == 0x83 && c <= 0xbc && c != 0xbb);
    };
    const auto join = [&](const Entry* entry, int begin, int end) {
        int best = INT_MAX, from = -1;
        for (const int i : ending[begin]) {
            const int right = nodes[i].entry ? nodes[i].entry->right : 0;
            const int total = nodes[i].total + matrix_[std::size_t(entry->left) * rights_ + right];
            if (total < best) { best = total; from = i; }
        }
        if (from < 0) return;
        nodes.push_back({entry, begin, end, from, best + entry->cost});
        ending[end].push_back(static_cast<int>(nodes.size()) - 1);
    };
    const Entry* const words = entries_ + count_ - 2; // the last two: unknown words
    for (std::size_t at = 0; at < text.size(); at += letter(at)) {
        if (ending[at].empty()) continue;
        bool known = false;
        std::size_t size = 0;
        for (int letters = 0; letters < 24 && at + size < text.size(); ++letters) {
            size += letter(at + size);
            const auto less = [&](const Entry& e, const char* key) {
                const int c = std::memcmp(pool_ + e.word, key, std::min<std::size_t>(e.size, size));
                return c < 0 || (c == 0 && e.size < size);
            };
            const Entry* e = std::lower_bound(entries_, words, text.data() + at, less);
            if (e == words || e->size < size || std::memcmp(pool_ + e->word, text.data() + at, size) != 0) break;
            for (; e != words && e->size == size && std::memcmp(pool_ + e->word, text.data() + at, size) == 0; ++e) {
                join(e, static_cast<int>(at), static_cast<int>(at + size));
                known = true;
            }
        }
        if (katakana(at)) { // a made-up name: all its letters, or the first one or two
            std::size_t end = at;
            int letters = 0;
            while (katakana(end)) { end += 3; if (++letters <= 2) join(words, static_cast<int>(at), static_cast<int>(end)); }
            if (letters > 2) join(words, static_cast<int>(at), static_cast<int>(end));
        } else if (!known) join(words + 1, static_cast<int>(at), static_cast<int>(at + letter(at)));
    }
    int best = INT_MAX, node = -1;
    for (const int i : ending[text.size()]) {
        const int right = nodes[i].entry ? nodes[i].entry->right : 0;
        if (nodes[i].total + matrix_[right] < best) { best = nodes[i].total + matrix_[right]; node = i; }
    }
    std::vector<std::string> result;
    for (; node > 0; node = nodes[node].previous)
        result.push_back(text.substr(nodes[node].begin, nodes[node].end - nodes[node].begin) + "," +
                         (pool_ + nodes[node].entry->feature));
    std::reverse(result.begin(), result.end());
    return result;
}
