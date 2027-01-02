#pragma once
// Splits Japanese text (UTF-8, full-width) into dictionary words, as MeCab does for
// Open JTalk, with the small dictionary that make_voice_dictionary.py writes.
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

class VoiceWords {
public:
    // data must stay where it is, at an even multiple of 4.
    bool open(const std::uint8_t* data, std::size_t size);
    // "word,kind,...,reading,pronunciation,accent,rule" for each word.
    std::vector<std::string> split(const std::string& text) const;

private:
    struct Entry { std::uint32_t word, feature; std::uint16_t left, right; std::int16_t cost; std::uint16_t size; };
    const Entry* entries_{};
    const std::int16_t* matrix_{};
    const char* pool_{};
    std::uint32_t count_{};
    std::uint16_t rights_{}, lefts_{};
};
