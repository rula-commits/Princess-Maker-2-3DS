#pragma once
// The game's letters are 16 lines high; of those the top screen can show fewer than 10,
// too few for many kanji. So text in windows is drawn again over the smaller picture,
// with a font made for 12 lines. The game leaves 22 lines for each row of its text,
// which is 13 there: it fits.
#include <cstdint>
#include <vector>

constexpr int kLettersW = 768, kLettersH = 240; // dots of the 800-dot screen, without its edges

void n3dsLettersStart(const std::uint8_t* font); // watches what the engine draws
// Looks where the letters still stand in the picture (640x480, RGBA). True: layer
// (kLettersW x kLettersH, RGBA) has changed. rows: which lines of the picture did.
bool n3dsLettersPaint(const std::uint8_t* picture, int firstRow, int endRow,
                      std::vector<std::uint32_t>& layer);
bool n3dsLettersAny(); // is there anything to lay over the picture?
