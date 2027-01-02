#pragma once
// Japanese text to sound: words, readings and accents (Open JTalk), then the voice.
#include <cstddef>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

// 24000 samples a second; return false to stop.
using VoiceSink = std::function<bool(const std::int16_t* samples, int count)>;
// Both must stay in memory.
bool voiceSpeechOpen(const std::uint8_t* words, std::size_t wordsSize,
                     const std::uint8_t* voice, std::size_t voiceSize);
// One piece from voicePieces(). False when there was nothing to say.
bool voiceSpeechSay(const std::string& piece, const VoiceSink& sink);
// The game's text (Shift-JIS) as sentences short enough to start speaking soon.
std::vector<std::string> voicePieces(const std::string& text);
// The reading, for tests.
std::string voiceReading(const std::string& piece);
