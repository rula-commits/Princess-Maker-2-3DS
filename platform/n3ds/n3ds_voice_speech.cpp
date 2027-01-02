#include "n3ds_voice_speech.hpp"

#include "n3ds_voice_words.hpp"
#include "pm2/pc98_text.hpp"
#include "../../third_party/hts_engine/voice_hts.h"

#include <algorithm>
#include <cstring>

extern "C" {
#include "../../third_party/open_jtalk/njd.h"
#include "../../third_party/open_jtalk/jpcommon.h"
#include "../../third_party/open_jtalk/mecab2njd.h"
#include "../../third_party/open_jtalk/njd2jpcommon.h"
#include "../../third_party/open_jtalk/njd_set_accent_phrase.h"
#include "../../third_party/open_jtalk/njd_set_accent_type.h"
#include "../../third_party/open_jtalk/njd_set_digit.h"
#include "../../third_party/open_jtalk/njd_set_long_vowel.h"
#include "../../third_party/open_jtalk/njd_set_pronunciation.h"
#include "../../third_party/open_jtalk/njd_set_unvoiced_vowel.h"
#include "../../third_party/open_jtalk/text2mecab.h"
}

namespace {
VoiceWords gWords;

void analyse(const std::string& piece, NJD& njd) {
    auto words = gWords.split(piece);
    std::vector<char*> lines;
    for (auto& word : words)
        if (word.rfind("\xe3\x80\x80", 0) != 0) lines.push_back(word.data()); // no spaces
    mecab2njd(&njd, lines.data(), static_cast<int>(lines.size()));
    njd_set_pronunciation(&njd);
    njd_set_digit(&njd);
    njd_set_accent_phrase(&njd);
    njd_set_accent_type(&njd);
    njd_set_unvoiced_vowel(&njd);
    njd_set_long_vowel(&njd);
}
struct Output { const VoiceSink& sink; bool begun{}; };
int receive(void* user, const short* samples, int count) {
    auto& out = *static_cast<Output*>(user);
    if (!out.begun) { // each piece starts with a silence: leave most of it out
        bool sound = false;
        for (int i = 0; i < count; ++i) sound |= samples[i] > 60 || samples[i] < -60;
        if (!sound) return 1;
        out.begun = true;
    }
    return out.sink(samples, count) ? 1 : 0;
}
} // namespace

bool voiceSpeechOpen(const std::uint8_t* words, std::size_t wordsSize,
                     const std::uint8_t* voice, std::size_t voiceSize) {
    return gWords.open(words, wordsSize) && voice_open(voice, voiceSize) != 0;
}
std::string voiceReading(const std::string& piece) {
    NJD njd;
    NJD_initialize(&njd);
    analyse(piece, njd);
    std::string result;
    for (const NJDNode* node = njd.head; node; node = node->next)
        if (node->pron) result += node->pron;
    NJD_clear(&njd);
    return result;
}
bool voiceSpeechSay(const std::string& piece, const VoiceSink& sink) {
    NJD njd;
    JPCommon common;
    NJD_initialize(&njd);
    JPCommon_initialize(&common);
    analyse(piece, njd);
    njd2jpcommon(&common, &njd);
    JPCommon_make_label(&common);
    Output output{sink};
    const bool said = JPCommon_get_label_size(&common) > 2 &&
        voice_speak(JPCommon_get_label_feature(&common), JPCommon_get_label_size(&common), receive, &output) != 0;
    JPCommon_clear(&common);
    NJD_clear(&njd);
    return said;
}

std::vector<std::string> voicePieces(const std::string& text) {
    std::string wide, error;
    if (!pm2::pc98_shift_jis_to_utf8(text, wide, error)) return {};
    for (std::size_t i = 0; i < wide.size(); ++i) // "+12"
        if ((wide[i] == '+' || wide[i] == '-') && i + 1 < wide.size() && wide[i + 1] >= '0' && wide[i + 1] <= '9')
            wide.replace(i, 1, wide[i] == '+' ? "プラス" : "マイナス");
    const auto swap = [&](const char* from, const char* to) {
        const std::size_t size = std::strlen(from), other = std::strlen(to);
        for (std::size_t at = 0; (at = wide.find(from, at)) != std::string::npos; at += other)
            wide.replace(at, size, to);
    };
    swap("\r", "");
    swap("．", "。");
    swap("，", "、");
    swap("Ｇ", "ゴールド");
    swap("＋", "プラス");
    swap("−", "マイナス");
    swap("－", "マイナス");
    swap("～", "ー");
    swap("・・・", "、");
    swap("…", "、");
    swap("「", "");
    swap("」", "。");
    swap("『", "");
    swap("』", "");
    swap("☆", "");
    swap("★", "");
    swap("○", "");
    swap("♪", "");
    std::vector<char> full(wide.size() * 3 + 64); // full width: letters, digits, old half kana
    std::string even;
    for (std::size_t from = 0; from <= wide.size();) { // text2mecab turns line ends into spaces
        const auto to = std::min(wide.find('\n', from), wide.size());
        if (text2mecab(full.data(), full.size(), wide.substr(from, to - from).c_str()) == TEXT2MECAB_RESULT_SUCCESS)
            even += full.data();
        even += '\n';
        from = to + 1;
    }
    wide = std::move(even);
    // The house of somebody: "ke" after a name in katakana, unless a longer word begins.
    for (std::size_t at = 0; (at = wide.find("家", at)) != std::string::npos; at += 3) {
        const auto byte = [&](std::size_t i) { return i < wide.size() ? static_cast<unsigned char>(wide[i]) : 0; };
        const bool name = at >= 3 && byte(at - 3) == 0xe3 &&
            (byte(at - 2) == 0x83 || (byte(at - 2) == 0x82 && byte(at - 1) >= 0xa1));
        const bool longer = byte(at + 3) >= 0xe4 && byte(at + 3) <= 0xe9;
        if (name && !longer) wide.replace(at, 3, "ケ");
    }
    // One sentence at a time; a long one also parts at a comma.
    std::vector<std::string> pieces;
    std::string piece;
    bool sound = false; // more than punctuation
    const auto finish = [&]() {
        if (sound) pieces.push_back(piece);
        piece.clear();
        sound = false;
    };
    for (std::size_t i = 0; i < wide.size();) {
        const auto c = static_cast<unsigned char>(wide[i]);
        const std::size_t size = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
        std::string letter = wide.substr(i, size);
        i += size;
        if (c == '\n') { finish(); continue; }
        const bool end = letter == "。" || letter == "？" || letter == "！", comma = letter == "、";
        if ((end || comma) && !sound) continue;
        piece += letter;
        sound |= !end && !comma && letter != "　" && letter != "・";
        if (end || (comma && piece.size() > 60) || piece.size() > 240) finish();
    }
    finish();
    return pieces;
}
