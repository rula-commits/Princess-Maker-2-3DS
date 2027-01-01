#pragma once
#include <string>
// Adds text to a file. A write can hold up a game for a tenth of a second and
// more, so on the console a small thread does it while the game goes on.
void n3dsAppend(const std::string& file, const std::string& text);
void n3dsFilesFinish(); // wait for the last one, before the program ends
