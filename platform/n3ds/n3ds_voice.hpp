#pragma once
// The voice that reads the game's Japanese. Recordings from 3ds/pm2x/voice.pack when
// the player has made some, otherwise a small voice that is part of the program.
#include <string>
#include <vector>

void n3dsVoiceOpen(const std::string& folder);  // finds voice.pack and voice.txt there
void n3dsVoiceClose();                          // before the sound goes away
bool n3dsVoiceOn();
void n3dsVoiceSwitch();                         // on or off, remembered
enum class VoiceWhen {
    Now,    // stop what is being said
    After,  // wait for it
    Latest  // wait for it, in place of anything else that waits
};
// Shift-JIS, one text each.
void n3dsVoiceSay(const std::vector<std::string>& lines, VoiceWhen when);
void n3dsVoiceQuiet();
std::string n3dsVoiceLastSaid();                // for tests
// What a recording is filed under: the text without punctuation and spaces.
unsigned long long n3dsVoiceKey(const std::string& line);
