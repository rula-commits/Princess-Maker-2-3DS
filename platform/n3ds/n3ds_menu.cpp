#include "n3ds_menu.hpp"
#include "n3ds_voice.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <cstring>
#include <cstdio>
#include <deque>
#include <unordered_set>

#include "n3ds_awards.hpp"
#include "n3ds_files.hpp"
#include "pm2/host_screen_context.hpp"
#include "pm2/new_game_setup.hpp"
#include "pm2/pc98_layout.hpp"
#include "pm2/pc98_text.hpp"
#include "pm2/presentation_input.hpp"
#include "pm2/retail_session.hpp"
#include "pm2/ui_layout_registry.hpp"

namespace {
extern std::vector<std::string> gSaid;
std::string readStory(const pm2::RetailSession& retail);
std::vector<std::pair<std::string, std::string>> readStats(const pm2::PM2GameStateView& view, std::vector<std::string>* said);
}
namespace {
#include "menu_english.inc"
#include "kana_font.inc"
// A line of the story: pieces of text, known by length and fingerprint only, and
// the daughter's name (1), the family name (2) or anything (3).
struct StoryPart { std::uint64_t print; std::uint16_t size, kind; };
struct StoryLine { const StoryPart* parts; std::size_t count; const char* english; };
#include "story_english.inc"
#include "letter_english.inc"

constexpr int kW = 320, kH = 240;
constexpr int kTop = 25;             // below the title and its furigana
constexpr int kBarY = 209, kBarH = 29; // footer buttons
constexpr std::uint32_t kBlack = 0x1a0a10, kCloth = 0x7c2440, kClothDark = 0x641a34,
    kGold = 0xf0c850, kGoldDark = 0xa87828, kStud = 0x5878c0, kWhite = 0xffffff,
    kSoft = 0xf4d8c0, kGrey = 0xa88890;

// The nine commands of the main menu, in the game's own order.
constexpr const char* kMainMenu[9] = {
    "\x83\x58\x83\x50\x83\x57\x83\x85\x81\x5b\x83\x8b", // schedule
    "\x83\x58\x83\x65\x81\x5b\x83\x5e\x83\x58",         // status
    "\x96\xba\x82\xc6\x98\x62\x82\xb7",                 // talk
    "\x8c\x92\x8d\x4e\x8a\xc7\x97\x9d",                 // health
    "\x83\x76\x83\x8d\x83\x74\x83\x42\x81\x5b\x83\x8b", // profile
    "\x8a\x58\x82\xc9\x8d\x73\x82\xad",                 // town
    "\x82\xa8\x8f\xe9\x82\xd6\x8d\x73\x82\xad",         // castle
    "\x8e\x9d\x82\xbf\x95\xa8",                         // items
    "\x8e\xe7\x8c\xec\x90\xaf\x82\xc9\x8b\x46\x82\xe9", // pray
};
constexpr char kFull[] = "\x91\x53\x91\xcc\x89\xe6\x96\xca"; // full picture
constexpr char kBack[] = "\x96\xdf\x82\xe9";                 // back
constexpr char kAwardsWord[] = "\x8e\xc0\x90\xd1";           // achievements
constexpr char kDone[] = "\x82\xa8\x82\xed\x82\xe8";        // done
constexpr char kDelete[] = "\x82\xe0\x82\xc7\x82\xe9";      // delete
constexpr char kDecide[] = "\x8c\x88\x92\xe8";             // OK
constexpr char kMonthWord[] = "\x8c\x8e";                 // month
constexpr const char* kMonths[12] = {"Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                     "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};
// Sounds of the 60 name letters, in the game's own order (down each column).
constexpr const char* kRomaji[60] = {
    "a", "i", "u", "e", "o", "ka", "ki", "ku", "ke", "ko", "sa", "shi", "su", "se", "so",
    "ta", "chi", "tsu", "te", "to", "na", "ni", "nu", "ne", "no", "ha", "hi", "fu", "he", "ho",
    "ma", "mi", "mu", "me", "mo", "ya", "-ya", "yu", "-yu", "yo", "ra", "ri", "ru", "re", "ro",
    "wa", "n", "-yo", "h>p", "k>g", "-tt", "o", "long", "star", "!", "-a", "-i", "-u", "-e", "-o"};
constexpr char kMenuWord[] = "\x83\x81\x83\x6a\x83\x85\x81\x5b"; // menu
constexpr const char* kVoiceIsOn = "\x89\xb9\x90\xba\x83\x49\x83\x93";
constexpr const char* kVoiceWord = "\x90\xba";
constexpr char kMainTitle[] = "\x83\x81\x83\x43\x83\x93\x83\x81\x83\x6a\x83\x85\x81\x5b";
constexpr char kRemoveWeapon[] = "\x95\x90\x8a\xed\x8a\x4f\x82\xb7";
constexpr char kRemoveArmor[] = "\x96\x68\x8b\xef\x8a\x4f\x82\xb7";
constexpr char kEmpty[] = "\x8b\xf3\x82\xab";                 // empty
constexpr const char* kDays[7] = {"Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
// What the save screen says after a choice: part of the line, then English.
constexpr struct { const char* part; const char* english; const char* reading; } kNotices[] = {
    {"\x8b\x4c\x98\x5e\x82\xb3\x82\xea\x82\xc4\x82\xa2\x82\xdc\x82\xb9\x82\xf1", "That slot is empty.", "\x82\xce\x82\xf1\x82\xb2\x82\xa4\x2f\x82\xab\x82\xeb\x82\xad"},
    {"\x8b\x4c\x98\x5e\x82\xb7\x82\xe9\x82\xcc\x82\xf0\x82\xe2\x82\xdf\x82\xdc\x82\xb5\x82\xbd", "Nothing was saved.", "\x82\xb6\x82\xa9\x82\xf1\x2f\x82\xab\x82\xeb\x82\xad"},
    {"\x96\xdf\x82\xb7\x82\xcc\x82\xf0\x82\xe2\x82\xdf\x82\xdc\x82\xb5\x82\xbd", "Nothing was loaded.", "\x82\xb6\x82\xa9\x82\xf1\x2f\x82\xe0\x82\xc7"},
    {"\x8b\x4c\x98\x5e\x8f\x6f\x97\x88\x82\xdc\x82\xb9\x82\xf1", "Disk error: it was not saved.", "\x82\xbd\x82\xdf\x2f\x82\xb6\x82\xa9\x82\xf1\x2f\x82\xab\x82\xeb\x82\xad\x82\xc5\x82\xab"},
    {"\x96\xdf\x82\xb9\x82\xdc\x82\xb9\x82\xf1", "Disk error: it was not loaded.", "\x82\xbd\x82\xdf\x2f\x82\xb6\x82\xa9\x82\xf1\x2f\x82\xe0\x82\xc7"},
    {"\x8b\x4c\x98\x5e\x82\xb5\x82\xdc\x82\xb5\x82\xbd", "Saved in slot ", "\x82\xce\x82\xf1\x2f\x82\xb6\x82\xa9\x82\xf1\x2f\x82\xab\x82\xeb\x82\xad"},
};
constexpr char kSaveIt[] = "\x8e\x9e\x8a\xd4\x82\xf0\x8b\x4c\x98\x5e\x82\xb7\x82\xe9"; // the save question's first choice
constexpr char kLoadIt[] = "\x8e\x9e\x8a\xd4\x82\xf0\x96\xdf\x82\xb7";
constexpr char kLeave[] = "\x95\xca\x82\xea\x82\xf0\x8d\x90\x82\xb0\x82\xe9"; // "leave this world for a while?"
constexpr char kToDos[] = "\x82\x63\x82\x6e\x82\x72\x82\xd6\x96\xdf\x82\xe8"; // "back to DOS"
constexpr char kSkip[] = "\x82\xc6\x82\xce\x82\xb7"; // skip
constexpr char kChoose[] = "\x91\x49\x91\xf0";               // choose

struct Box { int x, y, w, h; bool has(int px, int py) const {
    return px >= x && py >= y && px < x + w && py < y + h; } };
enum class Act { Item, Full, Back, Previous, Next, Reopen, Month, MonthBack,
                 Awards, AwardGroup, AwardsBack, Skip, Voice };
struct Button { Box box; Act act; int item; };

N3dsMenu gMenu;
const pm2::Pc98GlyphAtlas* gGlyphs = nullptr;
std::vector<Button> gButtons;
bool gFull = false;     // the player asked for the whole picture
bool gDirty = true;
unsigned gNumber = 0;   // of the page of buttons on show
int gTop = 240;         // see n3dsOverlayTop
bool gSkip = false;     // skipping the opening
int gPressed = -1;
int gArmed = -1;          // this button was read out; the next tap chooses it
int gPage = 0;              // our own pages of six shop cards
bool gOpenLastPage = false; // after going back to the game's previous page
constexpr int kCardsPerPage = 6;
int gMonth = -1;            // birthday: month chosen, or -1
N3dsAwardTracker gTracker;
bool gAwards = false;       // the achievement list is open
int gAwardGroup = -1, gAwardPage = 0;
constexpr int kAwardRows = 6;
std::vector<int> awardsIn(int group) {
    std::vector<int> result;
    for (int i = 0; i < n3dsAwardCount(); ++i)
        if (n3dsAward(i).group == group) result.push_back(i);
    return result;
}
int pages() {
    return gMenu.cards ? std::max(1, (static_cast<int>(gMenu.items.size()) + kCardsPerPage - 1) /
                                         kCardsPerPage) : 1;
}
std::array<std::uint8_t, kW * kH * 4> gPixels;

void dot(int x, int y, std::uint32_t rgb) {
    if (x < 0 || y < 0 || x >= kW || y >= kH) return;
    auto* p = &gPixels[(y * kW + x) * 4];
    p[0] = rgb >> 16; p[1] = rgb >> 8; p[2] = rgb; p[3] = 255;
}
void fill(const Box& b, std::uint32_t rgb) {
    for (int y = b.y; y < b.y + b.h; ++y)
        for (int x = b.x; x < b.x + b.w; ++x) dot(x, y, rgb);
}
void frame(const Box& b, std::uint32_t rgb) {
    fill({b.x, b.y, b.w, 1}, rgb);
    fill({b.x, b.y + b.h - 1, b.w, 1}, rgb);
    fill({b.x, b.y, 1, b.h}, rgb);
    fill({b.x + b.w - 1, b.y, 1, b.h}, rgb);
}
int wideWidth(const std::string& text) { return static_cast<int>(text.size()) * 8; }
void wide(int x, int y, const std::string& text, std::uint32_t rgb) {
    std::vector<pm2::Pc98TextToken> tokens;
    std::string error;
    if (!gGlyphs || !pm2::decodePc98Text(text, tokens, error)) return;
    for (const auto& token : tokens) {
        const auto found = gGlyphs->glyphs.find(token.glyph);
        if (found == gGlyphs->glyphs.end()) { x += 8 * token.sourceByteCount; continue; }
        const auto& g = found->second;
        for (int gy = 0; gy < g.height; ++gy)
            for (int gx = 0; gx < g.width; ++gx)
                if (g.coverage[gy * g.width + gx]) dot(x + gx, y + gy, rgb);
        x += g.width;
    }
}
bool isKanji(unsigned char high, unsigned char low) {
    return (high >= 0x88 && high <= 0x9f && !(high == 0x88 && low < 0x9f)) || (high >= 0xe0 && high <= 0xea);
}
int letterSize(const std::string& text, std::size_t at) {
    const auto byte = static_cast<unsigned char>(text[at]);
    return ((byte >= 0x81 && byte <= 0x9f) || byte >= 0xe0) && at + 1 < text.size() ? 2 : 1;
}
std::string readingFor(const std::string& japanese) {
    for (const auto& entry : kEnglish)
        if (entry.japanese && japanese == entry.japanese) return entry.reading;
    return {};
}
// Furigana: where each reading goes above its run of kanji. left and right limit
// how far a long reading may reach. Empty when it does not fit.
struct Ruby { int x; std::string kana; };
std::vector<Ruby> rubies(const std::string& text, std::string reading, int x, int left, int right) {
    std::vector<Ruby> result;
    if (reading.empty()) return result;
    for (std::size_t i = 0; i < text.size();) {
        const auto start = i;
        while (i < text.size() && letterSize(text, i) == 2 && isKanji(text[i], text[i + 1])) i += 2;
        if (i == start) { i += letterSize(text, i); continue; }
        const auto slash = reading.find('/');
        const auto kana = reading.substr(0, slash);
        reading = slash == std::string::npos ? "" : reading.substr(slash + 1);
        const int width = static_cast<int>(kana.size()) * 4 - 1;
        const int middle = x + static_cast<int>(start + i) * 4;
        result.push_back({middle - width / 2, kana});
    }
    const auto width = [](const Ruby& r) { return static_cast<int>(r.kana.size()) * 4 - 1; };
    for (std::size_t i = result.size(); i-- > 0;) // keep clear of the right edge...
        result[i].x = std::min(result[i].x, (i + 1 < result.size() ? result[i + 1].x - 3 : right) - width(result[i]));
    int from = left;
    for (auto& ruby : result) { // ...and of the left edge and each other
        ruby.x = std::max(ruby.x, from);
        from = ruby.x + width(ruby) + 3;
    }
    if (!result.empty() && from - 3 > right) result.clear();
    return result;
}
void drawRubies(const std::vector<Ruby>& list, int y, std::uint32_t rgb) {
    for (const auto& ruby : list)
        for (std::size_t i = 0; i + 1 < ruby.kana.size(); i += 2) {
            const int letter = static_cast<unsigned char>(ruby.kana[i + 1]) - 0x9f;
            if (letter < 0 || letter >= 83) continue;
            for (int gy = 0; gy < 8; ++gy)
                for (int gx = 0; gx < 8; ++gx)
                    if (kKanaFont[letter][gy] >> (7 - gx) & 1)
                        dot(ruby.x + static_cast<int>(i) * 4 + gx, y + gy, rgb);
        }
}
int smallWidth(const std::string& text) { return static_cast<int>(text.size()) * 6; }
void small(int x, int y, const std::string& text, std::uint32_t rgb) {
    for (const char c : text) {
        if (c >= 32 && c < 127)
            for (int gy = 0; gy < 12; ++gy)
                for (int gx = 0; gx < 6; ++gx)
                    if (kSmallFont[c - 32][gy] >> (7 - gx) & 1) dot(x + gx, y + gy, rgb);
        x += 6;
    }
}
void panel(const Box& b, bool lit, bool pressed) {
    for (int y = b.y; y < b.y + b.h; ++y)
        for (int x = b.x; x < b.x + b.w; ++x)
            dot(x, y, pressed ? kGold : lit ? kWhite : (x + y) & 1 ? kCloth : kClothDark);
    frame(b, kGoldDark);
    frame({b.x + 1, b.y + 1, b.w - 2, b.h - 2}, kGold);
}
void label(const Box& b, const std::string& japanese, std::vector<std::string> lines,
           bool lit, bool enabled) {
    lines.erase(std::remove(lines.begin(), lines.end(), ""), lines.end());
    const int room = b.h - 4;
    const int x = b.x + (b.w - wideWidth(japanese)) / 2;
    const auto ruby = rubies(japanese, readingFor(japanese), x, b.x + 3, b.x + b.w - 3);
    int kana = ruby.empty() ? 0 : 8;
    const auto height = [&] { return kana + 16 + static_cast<int>(lines.size()) * 12; };
    // Not enough height: put the last two small lines side by side. If that is
    // not possible the furigana goes first, then the small lines.
    const auto join = [&](int limit) {
        if (lines.size() < 2 || smallWidth(lines[lines.size() - 2] + " " + lines.back()) > limit) return false;
        const auto last = lines.back();
        lines.pop_back();
        lines.back() += " " + last;
        return true;
    };
    while (height() > room && join(b.w - 6)) {}
    if (height() > room) kana = 0;
    while (height() > room && !lines.empty()) if (!join(b.w - 4)) lines.pop_back();
    int y = b.y + (b.h - height()) / 2;
    if (kana) drawRubies(ruby, y, lit ? kClothDark : enabled ? kGold : kGrey);
    y += kana;
    wide(x, y, japanese, lit ? kBlack : enabled ? kWhite : kGrey);
    y += 16;
    for (const auto& line : lines) {
        small(b.x + (b.w - smallWidth(line)) / 2, y, line,
              lit ? kClothDark : enabled ? kSoft : kGrey);
        y += 12;
    }
}
void heading(const std::string& japanese, const std::string& english) {
    drawRubies(rubies(japanese, readingFor(japanese), 8, 1, kW), 0, kSoft);
    wide(8, 8, japanese, kGold);
    small(8 + wideWidth(japanese) + 6, 11, english, kSoft);
}

// Most columns whose cells still fit every label.
int columnsFor(const std::vector<N3dsMenuItem>& items) {
    const int count = static_cast<int>(items.size());
    int widest = 0;
    for (const auto& item : items)
        widest = std::max({widest, wideWidth(item.japanese), smallWidth(item.english)});
    for (int columns = count > 12 ? 4 : count > 6 ? 3 : count > 2 ? 2 : 1; columns > 1; --columns)
        if (widest + 5 <= (kW - 8 - (columns - 1) * 4) / columns) return columns;
    return 1;
}

void background() {
    for (int y = 0; y < kH; ++y)
        for (int x = 0; x < kW; ++x) dot(x, y, (x / 4 + y / 4) & 1 ? 0x3c1020 : 0x341020);
}
void grid(int count, int columns, int rows, int top, int height, Act act, int first) {
    const int w = (kW - 8 - (columns - 1) * 3) / columns;
    const int h = (height - (rows - 1) * 3) / rows;
    for (int i = 0; i < count; ++i)
        gButtons.push_back({{4 + i % columns * (w + 3), top + i / columns * (h + 3), w, h},
                            act, first + i});
}
void buildAwards() {
    background();
    const auto total = std::to_string(gTracker.earnedCount(gAwardGroup)) + " of " +
        std::to_string(gAwardGroup < 0 ? n3dsAwardCount()
                                       : static_cast<int>(awardsIn(gAwardGroup).size()));
    heading(kAwardsWord, gAwardGroup < 0 ? "Achievements" : n3dsAwardGroupName(gAwardGroup));
    small(kW - 8 - smallWidth(total), 11, total, kGold);
    if (gAwardGroup < 0) {
        grid(n3dsAwardGroups(), 2, 4, kTop, kBarY - kTop - 3, Act::AwardGroup, 0);
    } else {
        const int count = static_cast<int>(awardsIn(gAwardGroup).size());
        if (gAwardPage > 0) gButtons.push_back({{126, kBarY, 32, kBarH}, Act::Previous, 0});
        if ((gAwardPage + 1) * kAwardRows < count)
            gButtons.push_back({{162, kBarY, 32, kBarH}, Act::Next, 0});
    }
    gButtons.push_back({{198, kBarY, 118, kBarH}, Act::AwardsBack, 0});
}
void paintAwardRows() {
    if (gAwardGroup < 0) return;
    const auto list = awardsIn(gAwardGroup);
    for (int row = 0; row < kAwardRows; ++row) {
        const auto at = static_cast<std::size_t>(gAwardPage * kAwardRows + row);
        if (at >= list.size()) break;
        const bool done = gTracker.earned(list[at]);
        const auto& award = n3dsAward(list[at]);
        const Box box{4, kTop + row * 30, kW - 8, 29};
        fill(box, done ? kCloth : 0x2c0c18);
        frame(box, done ? kGold : 0x6c4450);
        const Box check{box.x + 6, box.y + 8, 13, 13};
        frame(check, done ? kGold : kGrey);
        if (done)
            for (int i = 0; i < 9; ++i) // a tick
                fill({check.x + 2 + i, check.y + (i < 3 ? 6 + i : 11 - i), 1, 3}, kGold);
        small(box.x + 26, box.y + 3, award.name, done ? kWhite : kSoft);
        small(box.x + 26, box.y + 15, award.goal, done ? kGold : kGrey);
    }
}
void buildKeys() {
    background();
    small(8, 3, gMenu.question, kSoft);
    frame({8, 16, 140, 20}, kGoldDark);
    wide(12, 18, gMenu.typed, kWhite);
    for (int i = 0; i < 60; ++i) // the game counts down each column
        gButtons.push_back({{4 + i / 5 * 26, 39 + i % 5 * 34, 25, 33}, Act::Item, i});
    gButtons.push_back({{4, kBarY, 92, kBarH}, Act::Full, 0});
    gButtons.push_back({{100, kBarY, 106, kBarH}, Act::Item, 61});
    gButtons.push_back({{210, kBarY, 106, kBarH}, Act::Item, 60});
}
void buildMonths() {
    background();
    small(8, 5, gMenu.question + (gMonth < 0 ? " Month:" : " Day:"), kSoft);
    if (gMonth < 0) {
        grid(12, 3, 4, 22, kBarY - 25, Act::Month, 0);
    } else {
        int first = -1, count = 0;
        for (std::size_t i = 0; i < gMenu.items.size(); ++i)
            if (gMenu.items[i].group == gMonth) { if (first < 0) first = int(i); ++count; }
        grid(count, 7, 5, 22, kBarY - 25, Act::Item, first);
    }
    gButtons.push_back({{4, kBarY, 118, kBarH}, Act::Full, 0});
    gButtons.push_back({{198, kBarY, 118, kBarH}, gMonth < 0 ? Act::Back : Act::MonthBack, 0});
}
void buildSlots() {
    background();
    heading(kChoose, gMenu.question);
    grid(10, 2, 5, kTop, kBarY - kTop - 2, Act::Item, 0); // 1 and 2 on the first row
    gButtons.push_back({{4, kBarY, 118, kBarH}, Act::Full, 0});
    gButtons.push_back({{198, kBarY, 118, kBarH}, Act::Back, 0});
}
void paintSlot(const Box& box, int number, const N3dsMenuItem& item, bool lit) {
    const auto digits = std::to_string(number);
    wide(box.x + 7, box.y + 2, digits, lit ? kBlack : kGold);
    if (item.japanese.empty()) {
        drawRubies(rubies(kEmpty, readingFor(kEmpty), box.x + 50, 0, kW), box.y + 4, lit ? kClothDark : kGrey);
        wide(box.x + 50, box.y + 12, kEmpty, lit ? kClothDark : kGrey);
        small(box.x + 88, box.y + 15, "Empty", lit ? kClothDark : kGrey);
        return;
    }
    small(box.x + box.w - 7 - smallWidth(item.english), box.y + 4, item.english,
          lit ? kClothDark : kSoft);
    wide(box.x + 5, box.y + 17, item.japanese, lit ? kBlack : kWhite);
}
void buildNotice() {
    background();
    gButtons.push_back({{16, 56, kW - 32, 110}, Act::Item, 0});
    gButtons.push_back({{4, kBarY, 118, kBarH}, Act::Full, 0});
}
void paintNotice(const Box& box, const N3dsMenuItem& item, bool lit) {
    std::string reading;
    for (const auto& notice : kNotices)
        if (reading.empty() && item.japanese.find(notice.part) != std::string::npos) reading = notice.reading;
    std::vector<std::string> lines(1);
    const bool wrap = item.japanese.size() > 34;
    for (std::size_t i = 0; i < item.japanese.size();) { // never split a letter
        const auto letter = item.japanese.substr(i, letterSize(item.japanese, i));
        if (lines.back().size() + letter.size() > 34) lines.emplace_back();
        lines.back() += letter;
        i += letter.size();
        if (wrap && letter == "\x81\x43" && i < item.japanese.size()) lines.emplace_back(); // comma
    }
    int y = box.y + 8;
    for (const auto& line : lines) {
        const int x = box.x + (box.w - wideWidth(line)) / 2;
        const auto ruby = rubies(line, reading, x, box.x + 3, box.x + box.w - 3);
        for (std::size_t i = 0; i < ruby.size(); ++i) { // the next line goes on from here
            const auto slash = reading.find('/');
            reading = slash == std::string::npos ? "" : reading.substr(slash + 1);
        }
        drawRubies(ruby, y, lit ? kClothDark : kGold);
        wide(x, y + 8, line, lit ? kBlack : kWhite);
        y += 26;
    }
    small(box.x + (box.w - smallWidth(item.english)) / 2, y + 4, item.english,
          lit ? kBlack : kSoft);
    small(box.x + (box.w - smallWidth(item.effect)) / 2, box.y + box.h - 20, item.effect,
          lit ? kBlack : kGold);
}
void buildNumbers() {
    background();
    small(8, 3, gMenu.question, kSoft);
    frame({8, 16, 60, 20}, kGoldDark);
    wide(14, 18, gMenu.typed, kWhite);
    grid(10, 5, 2, 42, 110, Act::Item, 0);
    gButtons.push_back({{100, 160, 120, 44}, Act::Item, 10});
    gButtons.push_back({{4, kBarY, 118, kBarH}, Act::Full, 0});
    gButtons.push_back({{198, kBarY, 118, kBarH}, Act::Back, 0});
}

std::vector<std::string> wrapped(const std::string& text, std::size_t width) {
    std::vector<std::string> lines;
    std::string line;
    const auto flush = [&] { if (!line.empty()) lines.push_back(line); line.clear(); };
    std::string word;
    for (const char c : text + "\n") {
        if (c != ' ' && c != '\n') { word += c; continue; }
        if (!word.empty() && !line.empty() && line.size() + 1 + word.size() > width) flush();
        if (!word.empty()) line += (line.empty() ? "" : " ") + word;
        word.clear();
        if (c == '\n') flush();
    }
    return lines;
}
// The story, wrapped; the last lines when there are too many.
std::vector<std::string> storyLines(std::size_t width) {
    auto lines = wrapped(gMenu.story, width);
    if (lines.size() > 6) lines.erase(lines.begin(), lines.end() - 6);
    return lines;
}
void build() {
    gButtons.clear();
    gPixels.fill(0);
    for (std::size_t i = 3; i < gPixels.size(); i += 4) gPixels[i] = 255;
    if (gMenu.items.empty() && gMenu.stats.size() > 9) { // Status or Profile
        background();
        small(8, 6, "Tap to go back", kGold);
        const int count = static_cast<int>(gMenu.stats.size());
        const int rows = std::max(1, (count + 1) / 2), step = std::min(17, (kH - 26) / rows);
        for (int i = 0; i < count; ++i) {
            const int x = i < rows ? 4 : 162, y = 23 + i % rows * step;
            fill({x, y, 154, step - 1}, i % rows & 1 ? kClothDark : kCloth);
            small(x + 4, y + (step - 13) / 2, gMenu.stats[i].first, kSoft);
            const auto& value = gMenu.stats[i].second;
            small(x + 150 - smallWidth(value), y + (step - 13) / 2, value, kWhite);
        }
        gTop = 0;
        return;
    }
    if (gMenu.items.empty()) {
        const int bottom = gMenu.skip ? 219 : 239;
        const auto lines = storyLines(50);
        if (!lines.empty()) {
            const int height = static_cast<int>(lines.size()) * 13 + 11;
            const Box box{0, bottom - height, kW, height};
            panel(box, false, false);
            for (std::size_t i = 0; i < lines.size(); ++i)
                small(10, box.y + 6 + static_cast<int>(i) * 13, lines[i], kWhite);
            gTop = box.y;
        } else gTop = gMenu.skip ? 220 : 240;
        if (gMenu.skip) gButtons.push_back({{70, 221, 180, 19}, Act::Skip, 0});
        return;
    }
    if (gFull) {
        gButtons.push_back({{100, 221, 120, 19}, Act::Reopen, 0});
        return; // drawn over the black bar below the picture
    }
    if (gAwards) return buildAwards();
    if (gMenu.keys) return buildKeys();
    if (gMenu.months) return buildMonths();
    if (gMenu.numbers) return buildNumbers();
    if (gMenu.slots) return buildSlots();
    if (gMenu.notice) return buildNotice();
    background();
    const std::string title = gMenu.mainMenu ? kMainTitle : kChoose;
    // A question in the game's text box goes above its answers.
    const auto asked = gMenu.question.empty() && !gMenu.mainMenu && !gMenu.cards ? storyLines(51)
                                                                : std::vector<std::string>{};
    if (asked.size() > 1) {
        small(6, 0, asked[asked.size() - 2], kSoft);
        small(6, 12, asked.back(), kSoft);
    } else if (asked.size() == 1 && asked[0].size() > 42) small(6, 6, asked[0], kSoft);
    else heading(title, gMenu.mainMenu ? "Main menu" : !asked.empty() ? asked[0]
                 : gMenu.question.empty() ? "Choose" : gMenu.question);

    const int first = gPage * (gMenu.cards ? kCardsPerPage : 0);
    const int count = gMenu.cards
        ? std::min(kCardsPerPage, static_cast<int>(gMenu.items.size()) - first)
        : static_cast<int>(gMenu.items.size());
    const int columns = gMenu.cards ? 2 : columnsFor(gMenu.items);
    if (pages() > 1) {
        const auto place = std::to_string(gPage + 1) + "/" + std::to_string(pages());
        small(kW - 8 - smallWidth(place), 11, place, kSoft);
    }
    // Shop cards keep the same places on every page, even a nearly empty one.
    const int rows = gMenu.cards && pages() > 1 ? kCardsPerPage / 2 : (count + columns - 1) / columns;
    const int w = (kW - 8 - (columns - 1) * 4) / columns;
    const int h = std::min(60, (kBarY - kTop - 3 - (rows - 1) * 3) / rows);
    const int top = kTop + (kBarY - kTop - 3 - rows * h - (rows - 1) * 3) / 2;
    for (int i = 0; i < count; ++i)
        gButtons.push_back({{4 + i % columns * (w + 4), top + i / columns * (h + 3), w, h},
                            Act::Item, first + i});
    gButtons.push_back({{4, kBarY, 118, kBarH}, Act::Full, 0});
    if (gPage > 0 || gMenu.previousX >= 0) gButtons.push_back({{126, kBarY, 32, kBarH}, Act::Previous, 0});
    if (gPage + 1 < pages() || gMenu.nextX >= 0) gButtons.push_back({{162, kBarY, 32, kBarH}, Act::Next, 0});
    if (gMenu.mainMenu) {
        gButtons.push_back({{126, kBarY, 190, kBarH}, Act::Awards, 0});
        gButtons.push_back({{228, 1, 88, 21}, Act::Voice, 0});
    }
    if (gMenu.canGoBack) gButtons.push_back({{198, kBarY, 118, kBarH}, Act::Back, 0});
}

void paint() {
    build();
    if (gAwards) paintAwardRows();
    for (std::size_t i = 0; i < gButtons.size(); ++i) {
        const auto& button = gButtons[i];
        const bool pressed = static_cast<int>(i) == gPressed;
        const auto side = [&](const char* japanese, const char* english) {
            panel(button.box, false, pressed);
            const int width = wideWidth(japanese) + 6 + smallWidth(english);
            const int x = button.box.x + (button.box.w - width) / 2;
            const auto ruby = rubies(japanese, readingFor(japanese), x, button.box.x + 3,
                                     button.box.x + button.box.w - 3);
            const int y = button.box.y + (ruby.empty() ? (button.box.h - 16) / 2 : 11);
            drawRubies(ruby, button.box.y + 3, pressed ? kClothDark : kGold);
            wide(x, y, japanese, pressed ? kBlack : kWhite);
            small(x + wideWidth(japanese) + 6, y + 3, english, pressed ? kBlack : kSoft);
        };
        switch (button.act) {
        case Act::Item: {
            const auto& item = gMenu.items[button.item];
            const bool lit = (gArmed >= 0 ? button.item == gArmed : item.selected) || pressed;
            if (gMenu.keys && button.item < 60) { // one letter and its sound
                fill(button.box, pressed ? kGold : item.selected ? kWhite : kCloth);
                frame(button.box, kGoldDark);
                wide(button.box.x + 4, button.box.y + 2, item.japanese, lit ? kBlack : kWhite);
                small(button.box.x + (25 - smallWidth(item.english)) / 2, button.box.y + 19,
                      item.english, lit ? kClothDark : kSoft);
                break;
            }
            if (gMenu.keys) { side(item.japanese.c_str(), item.english.c_str()); break; }
            panel(button.box, lit && !pressed, pressed);
            if (!lit)
                for (const int sx : {button.box.x + 4, button.box.x + button.box.w - 6})
                    for (const int sy : {button.box.y + 4, button.box.y + button.box.h - 6})
                        fill({sx, sy, 2, 2}, kStud);
            if (gMenu.slots) { paintSlot(button.box, button.item + 1, item, lit); break; }
            if (gMenu.notice) { paintNotice(button.box, item, lit); break; }
            label(button.box, item.japanese, {item.english, item.effect, item.price}, lit, item.enabled);
            break;
        }
        case Act::Full:
            if (gMenu.keys) {
                panel(button.box, false, pressed);
                small(button.box.x + 25, button.box.y + 7, "Picture", kSoft);
            } else side(kFull, "Picture");
            break;
        case Act::MonthBack: side(kBack, "Back"); break;
        case Act::AwardsBack: side(kBack, "Back"); break;
        case Act::Awards: {
            const auto text = "Achievements " + std::to_string(gTracker.earnedCount()) + "/" +
                              std::to_string(n3dsAwardCount());
            side(kAwardsWord, text.c_str());
            break;
        }
        case Act::Month: {
            panel(button.box, false, pressed);
            label(button.box, std::to_string(button.item + 1) + kMonthWord,
                  {kMonths[button.item]}, pressed, true);
            break;
        }
        case Act::AwardGroup: {
            panel(button.box, false, pressed);
            const std::string name = n3dsAwardGroupName(button.item);
            const auto count = std::to_string(gTracker.earnedCount(button.item)) + " of " +
                               std::to_string(awardsIn(button.item).size());
            small(button.box.x + (button.box.w - smallWidth(name)) / 2, button.box.y + 8, name,
                  pressed ? kBlack : kWhite);
            small(button.box.x + (button.box.w - smallWidth(count)) / 2, button.box.y + 22, count,
                  pressed ? kBlack : kGold);
            break;
        }
        case Act::Back: side(kBack, "Back"); break;
        case Act::Voice: {
            panel(button.box, n3dsVoiceOn(), pressed);
            const bool dark = pressed || n3dsVoiceOn();
            wide(button.box.x + 6, button.box.y + 3, kVoiceWord, dark ? kBlack : kWhite);
            small(button.box.x + 27, button.box.y + 5, n3dsVoiceOn() ? "Voice on" : "Voice off", dark ? kClothDark : kSoft);
            break;
        }
        case Act::Skip: side(kSkip, gSkip ? "Skipping..." : "Skip opening"); break;
        case Act::Reopen: side(kMenuWord, "Menu"); break;
        case Act::Previous:
        case Act::Next: {
            panel(button.box, false, pressed);
            const bool next = button.act == Act::Next;
            for (int column = 0; column < 7; ++column)
                fill({button.box.x + 12 + (next ? column : 6 - column),
                      button.box.y + 6 + column, 1, 14 - column * 2}, pressed ? kBlack : kWhite);
            break;
        }
        }
    }
}

// ---- the voice ----------------------------------------------------------
constexpr const char* kGoldWord = "\x83\x53\x81\x5b\x83\x8b\x83\x68";
std::vector<std::string> saidOf(const N3dsMenuItem& item) {
    std::vector<std::string> lines{item.said.empty() ? item.japanese : item.said};
    if (!item.spokenEffect.empty()) lines.push_back(item.spokenEffect);
    if (item.said.empty() && !item.price.empty()) // "70G"
        lines.push_back(item.price.substr(0, item.price.size() - 1) + kGoldWord);
    return lines;
}
// The questions that this screen asks itself, in Japanese.
std::string askedFor(const N3dsMenu& menu) {
    static constexpr struct { const char *english, *japanese; } kAsked[] = {
        {"Your family name", "\x96\xbc\x8e\x9a\x82\xf0\x93\xfc\x97\xcd\x82\xb5\x82\xc4\x82\xad\x82\xbe\x82\xb3\x82\xa2"},
        {"Your daughter's name", "\x96\xba\x82\xcc\x96\xbc\x91\x4f\x82\xf0\x93\xfc\x97\xcd\x82\xb5\x82\xc4\x82\xad\x82\xbe\x82\xb3\x82\xa2"},
        {"Your daughter's birthday", "\x96\xba\x82\xcc\x92\x61\x90\xb6\x93\xfa\x82\xf0\x91\x49\x82\xf1\x82\xc5\x82\xad\x82\xbe\x82\xb3\x82\xa2"},
        {"How old", "\x82\xa0\x82\xc8\x82\xbd\x82\xcc\x94\x4e\x97\xee\x82\xf0\x93\xfc\x97\xcd\x82\xb5\x82\xc4\x82\xad\x82\xbe\x82\xb3\x82\xa2"},
        {"Your birthday", "\x82\xa0\x82\xc8\x82\xbd\x82\xcc\x92\x61\x90\xb6\x93\xfa\x82\xf0\x91\x49\x82\xf1\x82\xc5\x82\xad\x82\xbe\x82\xb3\x82\xa2"},
        {"Your daughter's blood", "\x96\xba\x82\xcc\x8c\x8c\x89\x74\x8c\x5e\x82\xf0\x91\x49\x82\xf1\x82\xc5\x82\xad\x82\xbe\x82\xb3\x82\xa2"},
        {"Save game", "\x83\x5a\x81\x5b\x83\x75\x82\xb7\x82\xe9\x8f\xea\x8f\x8a\x82\xf0\x91\x49\x82\xf1\x82\xc5\x82\xad\x82\xbe\x82\xb3\x82\xa2"},
        {"Load game", "\x83\x8d\x81\x5b\x83\x68\x82\xb7\x82\xe9\x83\x66\x81\x5b\x83\x5e\x82\xf0\x91\x49\x82\xf1\x82\xc5\x82\xad\x82\xbe\x82\xb3\x82\xa2"},
        {"Choose a slot", "\x8f\xea\x8f\x8a\x82\xf0\x91\x49\x82\xf1\x82\xc5\x82\xad\x82\xbe\x82\xb3\x82\xa2"},
    };
    for (const auto& entry : kAsked)
        if (menu.question.rfind(entry.english, 0) == 0) return entry.japanese;
    return {};
}
// A button that is worth reading before it does something: not single letters.
bool readFirst() {
    return n3dsVoiceOn() && !gAwards && !gMenu.keys && !gMenu.numbers && !gMenu.months && !gMenu.notice;
}
void speakChanges(const N3dsMenu& before, bool newList, int focusBefore, int focusNow) {
    std::vector<std::string> lines;
    auto when = VoiceWhen::Now;
    if (gMenu.saidStats != before.saidStats) lines = gMenu.saidStats;
    if (gMenu.said != before.said) {
        std::size_t known = 0; // more lines in the same window: only the new ones
        while (known < before.said.size() && known < gMenu.said.size() && before.said[known] == gMenu.said[known]) ++known;
        if (known < before.said.size()) known = 0;
        else if (known > 0) when = VoiceWhen::After;
        lines.insert(lines.end(), gMenu.said.begin() + known, gMenu.said.end());
        // The days of a job go by faster than they can be read: the newest will do.
        if (gMenu.sceneW > 0 && before.sceneW > 0) when = VoiceWhen::Latest;
    }
    if (newList && !gMenu.items.empty()) {
        if (!gMenu.asked.empty()) lines.push_back(gMenu.asked);
        else if (gMenu.mainMenu && lines.empty()) lines.push_back(kMainTitle);
    } else if (!newList && focusNow >= 0 && focusNow != focusBefore && focusNow != gArmed && readFirst() &&
               focusNow < static_cast<int>(gMenu.items.size()) && lines.empty())
        lines = saidOf(gMenu.items[focusNow]); // moved there with the D-pad
    n3dsVoiceSay(lines, when);
}

std::string trimmed(const std::string& text) {
    const auto first = text.find_first_not_of(' ');
    if (first == std::string::npos) return {};
    return text.substr(first, text.find_last_not_of(' ') - first + 1);
}
bool same(const N3dsMenu& a, const N3dsMenu& b) {
    if (a.items.size() != b.items.size() || a.canGoBack != b.canGoBack || a.mainMenu != b.mainMenu || a.cards != b.cards || a.keys != b.keys || a.months != b.months ||
        a.sceneW != b.sceneW || a.said != b.said || a.saidStats != b.saidStats || a.sceneX != b.sceneX || a.skip != b.skip || a.story != b.story || a.stats != b.stats || a.numbers != b.numbers || a.slots != b.slots || a.notice != b.notice || a.question != b.question || a.typed != b.typed || a.firstId != b.firstId ||
        a.backIsRightClick != b.backIsRightClick || a.backX != b.backX || a.backY != b.backY ||
        a.previousX != b.previousX || a.nextX != b.nextX) return false;
    for (std::size_t i = 0; i < a.items.size(); ++i) {
        const auto& x = a.items[i];
        const auto& y = b.items[i];
        if (x.japanese != y.japanese || x.english != y.english || x.price != y.price || x.frameX != y.frameX ||
            x.frameY != y.frameY || x.enabled != y.enabled || x.selected != y.selected)
            return false;
    }
    return true;
}
// The save list's name field: daughter and family, 18 bytes each and a zero word.
std::string slotName(const std::string& buffer) {
    const auto field = [&](std::size_t from) {
        std::string text;
        for (std::size_t i = from; i < from + 18 && i < buffer.size() &&
                                   static_cast<unsigned char>(buffer[i]) > 0x20; ++i)
            text += buffer[i];
        return text;
    };
    const auto text = field(0) + "\x81\x45" + field(20);
    std::string fitted; // 18 bytes fit a button; do not cut a letter in half
    for (std::size_t i = 0; i < text.size();) {
        const auto byte = static_cast<unsigned char>(text[i]);
        const std::size_t size = (byte >= 0x81 && byte <= 0x9f) || byte >= 0xe0 ? 2 : 1;
        if (fitted.size() + size > 18) break;
        fitted += text.substr(i, size);
        i += size;
    }
    return fitted;
}
std::string oneLine(const std::string& text) {
    std::string result;
    for (const char c : text) if (static_cast<unsigned char>(c) >= 0x20) result += c;
    return trimmed(result);
}
} // namespace

std::string n3dsEnglishFor(const std::string& japanese) {
    for (const auto& entry : kEnglish)
        if (entry.japanese && japanese == entry.japanese) return entry.english;
    return {};
}
std::string n3dsEffectFor(const std::string& japanese) {
    std::string result, part;
    const auto finish = [&]() {
        if (part.empty()) return true;
        const auto number = part.find_first_of("+-");
        const auto word = "+" + part.substr(0, number);
        const auto english = n3dsEnglishFor(word);
        if (english.empty()) return false;
        if (!result.empty()) result += ' ';
        result += english;
        if (number != std::string::npos) result += part.substr(number);
        part.clear();
        return true;
    };
    for (std::size_t i = 0; i < japanese.size(); ++i) {
        const auto byte = static_cast<unsigned char>(japanese[i]);
        const bool pair = (byte >= 0x81 && byte <= 0x9f) || (byte >= 0xe0 && byte <= 0xfc);
        if (pair && i + 1 < japanese.size()) {
            const auto next = japanese.substr(i++, 2);
            if (next == "\x81\x43" || next == "\x81\x40") { // full-width comma, space
                if (!finish()) return {};
            } else part += next;
        } else if (byte == ' ') {
            if (!finish()) return {};
        } else part += static_cast<char>(byte);
    }
    return finish() ? result : std::string{};
}

N3dsMenu n3dsReadMenu(const pm2::PM2GameStateView& view,
                      const pm2::HostScreenContext& context,
                      const pm2::PresentationInputViewport& viewport,
                      int focusedId, bool backDisabled, int saving) {
    using Kind = pm2::PendingInputKind;
    N3dsMenu menu;
    const bool mainMenu = view.pendingInput == Kind::MainMenu;
    const bool choices = view.pendingInput == Kind::Dialog &&
        (view.pendingNative == "SLCT" || view.pendingNative == "SLCTX" ||
         view.pendingNative == "WWMUSYA");
    const bool cards = view.pendingInput == Kind::Dialog &&
        (view.pendingNative == "ITEMSLCT" || view.pendingNative == "ITEMST") &&
        view.pendingItemSelectorType >= 1 && view.pendingItemSelectorType <= 4;
    const bool setup = view.pendingInput == Kind::NewGameSetup;
    menu.slots = view.disk.open && view.pendingInput == Kind::SaveLoad;
    menu.notice = view.disk.open && view.pendingInput == Kind::None &&
                  view.pendingHostWait == pm2::PendingHostWaitKind::UserAck;
    if (!mainMenu && !choices && !cards && !setup && !menu.slots && !menu.notice) return menu;
    menu.mainMenu = mainMenu;
    menu.cards = cards && view.pendingItemSelectorType == 1;

    const auto details = pm2::build_ui_layout_details(view, context);
    const auto middleX = [&](const pm2::Pm2FocusRect& r) { return viewport.x + r.center_x(); };
    const auto middleY = [&](const pm2::Pm2FocusRect& r) { return viewport.y + r.center_y(); };
    if (menu.notice) {
        N3dsMenuItem item;
        item.japanese = oneLine(view.text.wids[5].text);
        for (const auto& notice : kNotices)
            if (item.english.empty() && item.japanese.find(notice.part) != std::string::npos)
                item.english = notice.english;
        if (!view.text.wids[5].open || item.english.empty() || item.japanese.size() > 64) return {};
        if (item.english.back() == ' ') item.english += std::to_string(view.disk.lastSelection) + ".";
        item.effect = "Tap to continue";
        item.frameX = viewport.x + 320;
        item.frameY = viewport.y + 200;
        menu.items.push_back(std::move(item));
        return menu;
    }
    if (menu.slots) {
        if (details.focus_targets.size() != 11 || view.disk.sideMenuLines != 1) return {};
        menu.question = saving == 1 ? "Save game: choose a slot"
                      : saving == 0 ? "Load game: choose a save" : "Choose a slot";
        for (const auto& target : details.focus_targets) {
            if (target.semantic_id == 11) { // "never mind"
                menu.canGoBack = true;
                menu.backIsRightClick = false;
                menu.backX = middleX(target.bounds);
                menu.backY = middleY(target.bounds);
                continue;
            }
            if (target.semantic_id != static_cast<int>(menu.items.size()) + 1) return {};
            const auto& slot = view.disk.slots[menu.items.size()];
            N3dsMenuItem item;
            if (slot.year != 0) {
                item.japanese = slotName(slot.nameBuffer);
                item.said = item.japanese + "\x81\x43" + std::to_string(slot.year) + "\x94\x4e" +
                            std::to_string(slot.month) + "\x8c\x8e" + std::to_string(slot.day) + "\x93\xfa";
                if (slot.month >= 1 && slot.month <= 12 && slot.weekday >= 0 && slot.weekday < 7)
                    item.english = std::string(kDays[slot.weekday]) + " " + std::to_string(slot.day) +
                        " " + kMonths[slot.month - 1] + " " + std::to_string(slot.year);
            }
            if (slot.year == 0) item.said = "\x8b\xf3\x82\xab";
            item.frameX = middleX(target.bounds);
            item.frameY = middleY(target.bounds);
            item.selected = target.semantic_id == focusedId;
            menu.items.push_back(std::move(item));
        }
        return menu;
    }
    if (setup) {
        using Stage = pm2::NewGameSetupStage;
        const auto& state = view.newGameSetup;
        const auto stage = state.stage;
        menu.canGoBack = stage != Stage::FamilyName;
        menu.keys = stage == Stage::FamilyName || stage == Stage::DaughterName;
        menu.months = stage == Stage::DaughterBirthday || stage == Stage::GuardianBirthday;
        menu.numbers = stage == Stage::GuardianAge;
        menu.question = state.namePrompt == 4 && state.nameBuffer.empty() ? "Please enter a name first."
            : stage == Stage::FamilyName ? "Your family name? (up to 8 letters)"
            : stage == Stage::DaughterName ? "Your daughter's name? (up to 8 letters)"
            : stage == Stage::DaughterBirthday ? "Your daughter's birthday?"
            : stage == Stage::GuardianAge ? "How old are you?"
            : stage == Stage::GuardianBirthday ? "Your birthday?"
            : "Your daughter's blood type?";
        menu.typed = menu.keys ? state.nameBuffer
            : menu.numbers && state.guardianAge > 0 ? std::to_string(state.guardianAge) : "";
        for (const auto& target : details.focus_targets) {
            const int id = target.semantic_id;
            N3dsMenuItem item;
            if (menu.keys) {
                if (id < 0 || id > 61) return {};
                item.japanese = id == 60 ? kDone : id == 61 ? kDelete
                    : std::string(pm2::newGameSetupNameButton(id + 1));
                item.english = id == 60 ? "Done" : id == 61 ? "Delete" : kRomaji[id];
            } else if (menu.months) {
                item.japanese = std::to_string(id % 32 + 1);
                item.group = (state.calendarStartMonth - 1 + id / 32) % 12;
            } else if (menu.numbers) {
                item.japanese = id < 10 ? std::to_string(id) : kDecide;
                item.english = id < 10 ? "" : "OK";
            } else {
                constexpr const char* types[4] = {"A", "B", "O", "AB"};
                if (id < 0 || id > 3) return {};
                item.japanese = types[id];
            }
            item.frameX = middleX(target.bounds);
            item.frameY = middleY(target.bounds);
            item.enabled = target.enabled;
            item.selected = id == focusedId;
            menu.items.push_back(std::move(item));
        }
        const std::size_t expected = menu.keys ? 62 : menu.numbers ? 11 : menu.months ? 365 : 4;
        if (menu.items.size() < expected || menu.items.size() > expected + 1) return {};
        if (menu.months)
            std::stable_sort(menu.items.begin(), menu.items.end(),
                [](const auto& a, const auto& b) { return a.group < b.group; });
        return menu;
    }
    for (const auto& target : details.focus_targets) {
        const int id = target.semantic_id;
        if (cards && id == pm2::Pc98WIDMULTShopLayout::cancelSemanticId) {
            menu.canGoBack = true;
            menu.backIsRightClick = false;
            menu.backX = middleX(target.bounds);
            menu.backY = middleY(target.bounds);
        } else if (cards && id == pm2::Pc98WIDMULTShopLayout::pageDownSemanticId) {
            if (target.enabled) {
                menu.previousX = middleX(target.bounds);
                menu.previousY = middleY(target.bounds);
            }
        } else if (cards && id == pm2::Pc98WIDMULTShopLayout::pageUpSemanticId) {
            if (target.enabled) {
                menu.nextX = middleX(target.bounds);
                menu.nextY = middleY(target.bounds);
            }
        } else if (cards && (id == pm2::Pc98WIDMULTShopLayout::removeWeaponSemanticId ||
                             id == pm2::Pc98WIDMULTShopLayout::removeArmorSemanticId)) {
            N3dsMenuItem item;
            item.japanese = id == pm2::Pc98WIDMULTShopLayout::removeWeaponSemanticId
                ? kRemoveWeapon : kRemoveArmor;
            item.english = n3dsEnglishFor(item.japanese);
            item.frameX = middleX(target.bounds);
            item.frameY = middleY(target.bounds);
            item.selected = id == focusedId;
            menu.items.push_back(std::move(item));
        } else if (id >= 0 && id < (mainMenu ? 9 : static_cast<int>(view.pendingOptions.size()))) {
            N3dsMenuItem item;
            item.japanese = mainMenu ? kMainMenu[id] : trimmed(view.pendingOptions[id]);
            item.english = n3dsEnglishFor(item.japanese);
            // Type 4 is the town: it has no prices, and the table still holds
            // those of the shop visited last.
            if (cards && view.pendingItemSelectorType != 4 &&
                id < static_cast<int>(view.pendingOptionGold.size()) &&
                view.pendingOptionGold[id] > 0)
                item.price = std::to_string(view.pendingOptionGold[id]) + "G";
            if (menu.cards && id < static_cast<int>(view.pendingOptionExtra.size()))
                item.effect = n3dsEffectFor(view.pendingOptionExtra[id]);
            if (!item.effect.empty()) item.spokenEffect = view.pendingOptionExtra[id];
            item.frameX = middleX(target.bounds);
            item.frameY = middleY(target.bounds);
            item.enabled = target.enabled;
            item.selected = id == focusedId;
            if (menu.items.empty()) menu.firstId = id;
            menu.items.push_back(std::move(item));
        } else {
            return {}; // something this screen does not know: show the picture
        }
    }
    if (menu.items.size() > 18) return {};
    for (const auto& item : menu.items)
        if (item.japanese.empty() || wideWidth(item.japanese) > kW - 16) return {};
    if (choices && view.disk.open && !menu.items.empty()) {
        const int slot = view.disk.lastSelection;
        if (slot >= 1 && slot <= 10) {
            const auto number = std::to_string(slot);
            if (menu.items[0].japanese == kSaveIt)
                menu.question = view.disk.slots[slot - 1].year != 0
                    ? "Slot " + number + " has a save. Replace it?" : "Save in slot " + number + "?";
            else if (menu.items[0].japanese == kLoadIt) menu.question = "Load slot " + number + "?";
        }
    } else if (choices && view.text.wids[1].open) {
        const auto text = oneLine(view.text.wids[1].text);
        if (text.find(kToDos) != std::string::npos) menu.question = "Close the game?";
        else if (text.find(kLeave) != std::string::npos) menu.question = "Leave the game for now?";
    }
    if (choices && view.pendingNative != "SLCTX" && !backDisabled) menu.canGoBack = true;
    // Lessons and belongings have no "never mind" of their own: there a right click
    // goes back.
    if (cards && !menu.canGoBack && !menu.items.empty()) menu.canGoBack = menu.backIsRightClick = true;
    return menu;
}

void n3dsShowMenu(N3dsMenu menu, const pm2::Pc98GlyphAtlas* glyphs) {
    // The focus moves through a year of days on its own; that is no reason to
    // redraw, and a birthday button needs no highlight.
    if (menu.months) for (auto& item : menu.items) item.selected = false;
    if (same(menu, gMenu) && glyphs == gGlyphs) return;
    // Keep our page while the same list stays open; follow the D-pad to others.
    const auto focus = [](const N3dsMenu& m) {
        for (std::size_t i = 0; i < m.items.size(); ++i) if (m.items[i].selected) return int(i);
        return -1;
    };
    const bool newList = menu.items.size() != gMenu.items.size() || menu.items.empty() ||
                         menu.firstId != gMenu.firstId ||
                         menu.items.front().japanese != gMenu.items.front().japanese ||
                         menu.slots != gMenu.slots || (!menu.keys && !menu.numbers && menu.question != gMenu.question);
    if (!menu.months || menu.question != gMenu.question) gMonth = -1;
    if (!menu.mainMenu && gAwards) gAwards = false;
    const int before = newList ? -1 : focus(gMenu), now = focus(menu);
    const N3dsMenu previous = std::move(gMenu);
    gMenu = std::move(menu);
    if (newList) {
        ++gNumber;
        gArmed = -1;
        gPage = gOpenLastPage ? pages() - 1 : 0;
        gOpenLastPage = false;
    }
    if (gMenu.cards && now >= 0 && now != before) gPage = now / kCardsPerPage;
    const int armed = gArmed;
    if (now >= 0 && now != before) gArmed = now == gArmed ? gArmed : -1; // the D-pad took over
    gPage = std::clamp(gPage, 0, pages() - 1);
    gGlyphs = glyphs;
    gDirty = true;
    speakChanges(previous, newList, before, now == armed ? before : now);
}
void n3dsShowMenu(const pm2::RetailSession* retail, int focusedId,
                  const pm2::PresentationInputViewport& viewport,
                  const pm2::Pc98GlyphAtlas* glyphs) {
    // Saving or loading? The script knows when it opens the list: loading at the
    // title, otherwise by the last choice ("save game" is the first one).
    static bool listOpen = false;
    static int saving = -1;
    N3dsMenu menu;
    if (retail) {
        const auto& runtime = retail->session().runtime();
        const auto& view = retail->view();
        if (!view.disk.open) listOpen = false;
        else if (!listOpen) {
            listOpen = true;
            const int choice = runtime.variable("ISLCT");
            const int mode = runtime.variable("FLG_LOAD_MODE"); // 2 and 3: at the title
            saving = mode == 2 || mode == 3 || choice == 1 ? 0 : choice == 0 ? 1 : -1;
        }
        menu = n3dsReadMenu(view, retail->screenContext(), viewport, focusedId,
            runtime.variable("FLAG_LEFT_BOTTON_DISABLE") != 0, saving);
        menu.story = readStory(*retail);
        menu.said = gSaid;
        menu.asked = askedFor(menu);
        menu.stats = readStats(view, &menu.saidStats);
        if (menu.stats.size() < 10) { // a small window: one line above the text
            menu.saidStats.clear();
            std::string line;
            for (const auto& [name, value] : menu.stats) {
                const auto part = name == " " ? value : name + (value.empty() ? "" : " " + value);
                // Never part a name from its number.
                const auto row = line.size() - (line.rfind('\n') + 1);
                if (!line.empty()) line += row + part.size() + 3 > 50 ? ",\n" : ",  ";
                line += part;
            }
            menu.stats.clear();
            if (!line.empty()) menu.story = line + (menu.story.empty() ? "" : "\n" + menu.story);
        }
        menu.skip = view.currentProgram == "OPENING.TXT";
        // A lesson's or a job's moving picture, from its first drawing until its window
        // closes. Contests use a bigger window with more around it: those stay whole.
        static bool drawn = false;
        const int step = runtime.variable("PM2_ANIME_FUNCTION");
        if (runtime.variable("PM2_ANIME_ACTIVE") == 0 || step == 1) drawn = false;
        else if (step == 5) drawn = true; // 5 shows the picture that 4 and 7 made
        if (drawn && runtime.variable("PM2_ANIME_WIDTH") == 40 && menu.items.empty() && menu.stats.empty()) {
            menu.sceneX = runtime.variable("PM2_ANIME_X") * 8;
            menu.sceneY = runtime.variable("PM2_ANIME_Y") + viewport.y;
            menu.sceneW = 320;
            menu.sceneH = runtime.variable("PM2_ANIME_HEIGHT");
        }
    } else listOpen = false;
    n3dsShowMenu(std::move(menu), glyphs);
}

bool n3dsMenuVisible() { return !gMenu.items.empty() && !gFull; }
bool n3dsMenuCovers(int x, int y) {
    if (gMenu.items.empty()) return gMenu.skip && x >= 70 && x < 250 && y >= 221;
    return !gFull || (x >= 100 && x < 220 && y >= 221);
}
N3dsMenuClick n3dsMenuPress(int x, int y) {
    build();
    gDirty = true;
    gPressed = -1;
    for (std::size_t i = 0; i < gButtons.size(); ++i) {
        const auto& button = gButtons[i];
        if (!button.box.has(x, y)) continue;
        gPressed = static_cast<int>(i);
        switch (button.act) {
        case Act::Item: {
            const auto& item = gMenu.items[button.item];
            if (readFirst() && gArmed != button.item) { // the first tap only reads it
                gArmed = button.item;
                n3dsVoiceSay(saidOf(item), VoiceWhen::Now);
                return {};
            }
            return {item.enabled, false, item.frameX, item.frameY};
        }
        case Act::Full: gFull = true; gPressed = -1; ++gNumber; return {};
        case Act::Reopen: gFull = false; gPressed = -1; ++gNumber; return {};
        case Act::Back: return {true, gMenu.backIsRightClick, gMenu.backX, gMenu.backY};
        case Act::Month: gMonth = button.item; gPressed = -1; ++gNumber; return {};
        case Act::MonthBack: gMonth = -1; gPressed = -1; ++gNumber; return {};
        case Act::Voice:
            n3dsVoiceSwitch();
            n3dsVoiceSay({kVoiceIsOn}, VoiceWhen::Now); // silent when it is off now
            return {};
        case Act::Skip: n3dsSkipPress(); return {};
        case Act::Awards: gAwards = true; gAwardGroup = -1; gPressed = -1; ++gNumber; return {};
        case Act::AwardGroup: gAwardGroup = button.item; gAwardPage = 0; gPressed = -1; ++gNumber; return {};
        case Act::AwardsBack:
            if (gAwardGroup >= 0) gAwardGroup = -1; else gAwards = false;
            gPressed = -1;
            ++gNumber;
            return {};
        case Act::Previous:
            if (gAwards) { --gAwardPage; gPressed = -1; ++gNumber; return {}; }
            if (gPage > 0) { --gPage; gPressed = -1; ++gNumber; return {}; }
            gOpenLastPage = gMenu.cards;
            return {true, false, gMenu.previousX, gMenu.previousY};
        case Act::Next:
            if (gAwards) { ++gAwardPage; gPressed = -1; ++gNumber; return {}; }
            if (gPage + 1 < pages()) { ++gPage; gPressed = -1; ++gNumber; return {}; }
            return {true, false, gMenu.nextX, gMenu.nextY};
        }
    }
    return {};
}
int n3dsOverlayTop() { return gMenu.items.empty() ? gTop : 240; }
bool n3dsScene(int& x, int& y, int& w, int& h) {
    if (gMenu.sceneW == 0 || !gMenu.items.empty()) return false;
    x = gMenu.sceneX; y = gMenu.sceneY; w = gMenu.sceneW; h = gMenu.sceneH;
    return true;
}

// ---- the story in English -----------------------------------------------
namespace {
// Full-width katakana to letters, for the two names the player typed.
std::string romaji(const std::string& text) {
    static constexpr const char* kSounds[86] = {
        "-a", "a", "-i", "i", "-u", "u", "-e", "e", "-o", "o", "ka", "ga", "ki", "gi", "ku", "gu", "ke",
        "ge", "ko", "go", "sa", "za", "shi", "ji", "su", "zu", "se", "ze", "so", "zo", "ta", "da", "chi",
        "ji", "-", "tsu", "zu", "te", "de", "to", "do", "na", "ni", "nu", "ne", "no", "ha", "ba", "pa",
        "hi", "bi", "pi", "fu", "bu", "pu", "he", "be", "pe", "ho", "bo", "po", "ma", "mi", "mu", "me",
        "mo", "-ya", "ya", "-yu", "yu", "-yo", "yo", "ra", "ri", "ru", "re", "ro", "-wa", "wa", "i", "e",
        "o", "n", "vu", "ka", "ke"};
    std::string result;
    bool twice = false;
    for (std::size_t i = 0; i < text.size(); i += letterSize(text, i)) {
        if (letterSize(text, i) == 1) {
            if (text[i] > ' ' && text[i] < 127) result += text[i];
            continue;
        }
        const int high = static_cast<unsigned char>(text[i]), low = static_cast<unsigned char>(text[i + 1]);
        if (high == 0x81 && low == 0x49) { result += '!'; continue; }
        if (high != 0x83 || low < 0x40 || low > 0x96 || low == 0x7f) continue; // long mark, signs
        std::string sound = kSounds[low - 0x40 - (low > 0x7f)];
        if (sound == "-") { twice = true; continue; }
        if (sound[0] == '-') { // a small letter changes the one before it
            sound.erase(0, 1);
            if (!result.empty() && std::strchr("aiueo", result.back())) {
                const bool shja = result.size() > 2 && (result.compare(result.size() - 3, 3, "shi") == 0 ||
                    result.compare(result.size() - 3, 3, "chi") == 0);
                const bool ji = result.size() > 1 && result.compare(result.size() - 2, 2, "ji") == 0;
                if (sound.size() == 1 && result.back() != 'u' && result.back() != 'e' && result.back() != 'o' && !shja && !ji) {
                    result += sound;
                    continue;
                }
                result.pop_back();
                if (shja || ji) sound = sound.substr(sound.size() - 1);
            }
        } else if (twice) sound = (sound[0] == 'c' ? 't' : sound[0]) + sound;
        twice = false;
        result += sound;
    }
    if (!result.empty() && result[0] >= 'a' && result[0] <= 'z') result[0] = result[0] - 'a' + 'A';
    return result;
}
// Without punctuation, spaces and line ends, as make_story.py writes its keys.
std::string bare(const std::string& text) {
    std::string result;
    for (std::size_t i = 0; i < text.size();) {
        const int size = letterSize(text, i);
        const auto letter = text.substr(i, size);
        i += size;
        if (size == 1) {
            const auto c = static_cast<unsigned char>(letter[0]);
            if (c > ' ' && !std::strchr("!?,.", c)) result += letter;
        } else if (letter[0] != '\x81' || !std::strchr("\x75\x76\x77\x78\x43\x44\x41\x42\x45\x49\x48\x40\x64\x63", letter[1]))
            result += letter;
    }
    return result;
}
// A text, ready for asking "does this piece stand here?" quickly.
struct Printed {
    const std::string& text;
    std::vector<std::uint64_t> sums, powers; // as in make_story.py
    explicit Printed(const std::string& t) : text(t), sums(t.size() + 1), powers(t.size() + 1) {
        constexpr std::uint64_t base = 0x9E3779B97F4A7C15ull;
        powers[0] = 1;
        for (std::size_t i = 0; i < t.size(); ++i) {
            sums[i + 1] = sums[i] * base + static_cast<unsigned char>(t[i]) + 1;
            powers[i + 1] = powers[i] * base;
        }
    }
    bool holds(const StoryPart& part, std::size_t at) const {
        return part.size <= text.size() - at &&
               sums[at + part.size] - sums[at] * powers[part.size] == part.print;
    }
};
// What stands for {?} is kept in found.
bool matches(const StoryPart* part, const StoryPart* last, const Printed& text, std::size_t at,
             const std::string& daughter, const std::string& family, std::vector<std::string>& found) {
    for (; part != last; ++part) {
        if (part->kind == 0) {
            if (!text.holds(*part, at)) return false;
            at += part->size;
        } else if (part->kind == 3) {
            for (std::size_t end = at + 1; end <= text.text.size(); ++end) {
                const auto before = found.size();
                found.emplace_back(text.text, at, end - at);
                if (matches(part + 1, last, text, end, daughter, family, found)) return true;
                found.resize(before);
            }
            return false;
        } else {
            const auto& name = part->kind == 1 ? daughter : family;
            if (text.text.compare(at, name.size(), name) != 0) return false;
            at += name.size();
        }
    }
    return at == text.text.size();
}
std::string plain(const std::string& text) { // a number, or a name we know
    std::string digits;
    for (std::size_t i = 0; i < text.size(); i += letterSize(text, i)) {
        if (letterSize(text, i) == 1) { digits += text[i]; continue; }
        const int high = static_cast<unsigned char>(text[i]), low = static_cast<unsigned char>(text[i + 1]);
        if (high == 0x82 && low >= 0x4f && low <= 0x58) digits += static_cast<char>('0' + low - 0x4f);
        else if (high == 0x82 && low >= 0x60 && low <= 0x79) digits += static_cast<char>('A' + low - 0x60);
        else {
            const auto english = n3dsEnglishFor(text);
            if (!english.empty()) return english;
            const auto sounds = romaji(text);
            return sounds.empty() ? "something" : sounds;
        }
    }
    return digits;
}
std::string gNotesFile;
std::unordered_set<std::size_t> gNoted;
std::string gNotes; // not written yet
int gNotesWaiting = 0;
void noteLine(const std::string& program, std::string line, const std::string& daughter,
              const std::string& family) {
    if (gNotesFile.empty()) return;
    bool japanese = false;
    for (const char c : line) japanese |= static_cast<unsigned char>(c) >= 0x80;
    if (!japanese) return;
    const auto mark = [&](const std::string& name, const char* with) {
        if (name.size() < 4) return;
        for (std::size_t at = 0; (at = line.find(name, at)) != std::string::npos; at += 3) line.replace(at, name.size(), with);
    };
    mark(daughter, "{D}");
    mark(family, "{F}");
    std::string shape; // numbers change all the time: one note is enough
    for (const char c : line) if (c < '0' || c > '9') shape += c;
    if (!gNoted.insert(std::hash<std::string>{}(shape)).second) return;
    gNotes += program + "\t" + line + "\r\n";
    if (++gNotesWaiting >= 12) n3dsStoryNotesSave();
}
using Stats = std::vector<std::pair<std::string, std::string>>;
Stats readStats(const pm2::PM2GameStateView& view, std::vector<std::string>* said) {
    Stats stats;
    if (!view.graph.pageOpen) return stats;
    for (const auto& window : view.graph.wids) {
        if (!window.active) continue;
        int row = -1;
        for (const auto& record : window.records) {
            ++row;
            std::string label = trimmed(record.label), value, spoken; // spoken: in Japanese
            while (label.rfind("\x81\x40", 0) == 0) label.erase(0, 2); // wide space
            auto english = n3dsEnglishFor(label);
            if (window.kind == 10) { // equipment: what it is, then its name
                value = english;
                spoken = label;
                label = trimmed(record.itemText);
                english = n3dsEnglishFor(label);
                if (value.empty()) continue;
            }
            if (english.empty()) continue;
            if (window.kind == 6) value = plain(spoken = trimmed(record.valueText));
            else if (window.kind == 7) {
                if (row > 1) continue; // height and weight
                char text[24];
                std::snprintf(text, sizeof text, "%d.%d %s", record.value / 100, record.value / 10 % 10, row ? "kg" : "cm");
                value = text;
                spoken = std::to_string(record.value / 100) + "." + std::to_string(record.value / 10 % 10) +
                         (row ? "\x83\x4c\x83\x8d" : "\x83\x5a\x83\x93\x83\x60");
            } else if (window.kind == 11) value = std::to_string(record.value) + "G", spoken = std::to_string(record.value) + "\x83\x53\x81\x5b\x83\x8b\x83\x68";
            else if (window.kind != 10 && !(window.kind == 8 && row > 2)) value = std::to_string(record.value);
            if (said) said->push_back(label + "\x81\x43" + (spoken.empty() ? value : spoken));
            if (smallWidth(english) + smallWidth(value) > 142) { // two lines
                stats.emplace_back(english.substr(0, 24), "");
                english = " ";
                if (value.empty()) continue;
            }
            stats.emplace_back(english, value);
        }
    }
    return stats;
}
// The pages that scroll by after the last birthday: the daughter's letter, the
// results, the credits. The English moves along with the Japanese.
std::string readLetter(const pm2::RetailSession& retail) {
    static std::string lastText;
    static std::vector<std::string> lines;
    static std::size_t top = 0;
    const auto& view = retail.view();
    const auto& runtime = retail.session().runtime();
    auto text = runtime.stringVariable("PM2_EDTX_TEXT");
    if (view.currentProgram == "EESTAF.TXT") { // two pages are written before the first one scrolls
        const int page = runtime.variable("PM2_ENDING_STAFF_SHOWN");
        text = page == 0 ? std::string{} : runtime.stringVariable("PM2_ENDING_STAFF_TEXT_" + std::to_string(page));
        // The results are page 3; the farewell fades in below them.
        if (page == 3 && runtime.variable("PM2_ENDING_ANIM_SELECTOR") == 0) {
            const auto farewell = n3dsStoryFor(runtime.stringVariable("PM2_PIC_TEXT"), view.daughterName, view.familyName);
            if (!farewell.empty()) return farewell;
        }
    }
    if (text != lastText) {
        lastText = text;
        top = 0;
        lines = wrapped(n3dsLetterFor(text, view.daughterName, view.familyName,
                                      view.currentProgram == "EESTAF.TXT"), 50);
    }
    if (const int kind = runtime.variable("PM2_ENDING_ANIM_SELECTOR"); kind != 0 && lines.size() > 6) {
        const int total = kind == 18 ? runtime.variable("PM2_ENDING_PRINT_LINE_COUNT") * 26 // letters
                                     : runtime.variable("PM2_ENDING_SCROLL_COUNT");
        const int room = static_cast<int>(lines.size()) - 6;
        if (total > 0) top = static_cast<std::size_t>(std::clamp(
            (runtime.variable("PM2_ENDING_ANIM_FRAME") * (room + 1)) / total, 0, room));
    }
    std::string page;
    for (std::size_t i = top; i < lines.size() && i < top + 6; ++i) page += (page.empty() ? "" : "\n") + lines[i];
    return page;
}
// The opening begins with brush writing, a picture of ten lines that scrolls up.
// English for its three parts, each from when its first line comes into view.
const char* readScroll(const pm2::PmBasicRuntime& runtime) {
    const int frame = runtime.variable("PM2_OPENING_SCROLL_FRAME");
    if (frame == 0) return nullptr;
    const int risen = frame *
                      std::max(1, runtime.variable("PM2_ENDING_SCROLL_STEP"));
    if (risen < 16 || risen > 810) return "";
    if (risen < 240)
        return "There was a city upon the earth.\n"
               "Its king gloried in his might,\n"
               "and its people grew proud in their wealth.";
    if (risen < 490)
        return "Those above slighted heaven and held no rites.\n"
               "Those below gave themselves to wine and pleasure\n"
               "and did no work. Angered by this, the Lord of\n"
               "Heaven sent a decree to summon the Demon King.";
    return "The Demon King is lord of the underworld.\n"
           "With heaven's command,\n"
           "he goes to strike down the earth.";
}
std::vector<std::string> gSaid; // what readStory() read, in Japanese
std::string readStory(const pm2::RetailSession& retail) {
    static std::string lastText, lastEnglish, lastProgram;
    static bool lastDone = false;
    const auto& view = retail.view();
    if (view.currentProgram.rfind("EEGIR", 0) == 0 || view.currentProgram == "EEWORK.TXT" ||
        view.currentProgram == "EESTAF.TXT") {
        lastText.clear();
        const auto page = readLetter(retail);
        // Her letter as one text: its lines end anywhere. Not the credits.
        static std::string letter;
        auto text = view.currentProgram == "EESTAF.TXT" ? std::string{} :
                    retail.session().runtime().stringVariable("PM2_EDTX_TEXT");
        if (page.find("ot translated") != std::string::npos) text.clear();
        if (text != letter) {
            letter = text;
            std::string whole;
            for (const char c : text) if (static_cast<unsigned char>(c) >= ' ') whole += c;
            gSaid.clear();
            if (!whole.empty()) gSaid.push_back(whole);
        }
        return page;
    }
    if (view.currentProgram == "OPENING.TXT")
        if (const char* scroll = readScroll(retail.session().runtime())) { gSaid.clear(); return scroll; }
    const int window = view.text.currentWindow;
    std::string text;
    if (window >= 1 && window < static_cast<int>(view.text.wids.size()) && window != 4 &&
        view.text.wids[window].open) text = view.text.wids[window].text;
    if (view.currentProgram == "OPENING.TXT") { // its own text drawer
        const auto words = retail.session().runtime().stringVariable("PM2_OPENING_CHILD_TEXT");
        if (!words.empty()) text = words;
    }
    // The last line is complete once the game waits for the player.
    const bool done = view.pendingInput != pm2::PendingInputKind::None ||
                      view.pendingHostWait == pm2::PendingHostWaitKind::UserAck ||
                      view.currentProgram == "OPENING.TXT";
    if (view.currentProgram != lastProgram) {
        lastProgram = view.currentProgram;
        if (lastProgram == "MAINLOOP.TXT") n3dsStoryNotesSave();
    }
    static auto lastSave = std::chrono::steady_clock::now();
    if (gNotesWaiting && std::chrono::steady_clock::now() - lastSave > std::chrono::seconds(20)) {
        lastSave = std::chrono::steady_clock::now();
        n3dsStoryNotesSave();
    }
    if (text == lastText && done == lastDone) return lastEnglish;
    lastText = text;
    lastDone = done;
    lastEnglish.clear();
    gSaid.clear();
    for (std::size_t from = 0; from < text.size();) {
        const auto end = text.find("\r\n", from);
        const auto line = text.substr(from, end == std::string::npos ? end : end - from);
        from = end == std::string::npos ? text.size() : end + 2;
        if (bare(line).empty()) { // silence
            if (line.find("\x81\x45") != std::string::npos) lastEnglish += (lastEnglish.empty() ? "" : "\n") + std::string("...");
            continue;
        }
        const auto english = n3dsStoryFor(line, view.daughterName, view.familyName);
        // Lines that are left out of the English are not read out either.
        if (!english.empty() && english[0] != '(' && (end != std::string::npos || done)) gSaid.push_back(line);
        if (!english.empty()) lastEnglish += (lastEnglish.empty() ? "" : "\n") + english;
        else if (end != std::string::npos || done)
            noteLine(view.currentProgram, line, view.daughterName, view.familyName);
    }
    return lastEnglish;
}
} // namespace
namespace {
// How much of text a line without {?} covers from there, or 0.
std::size_t begins(const StoryLine& line, const Printed& text, std::size_t from,
                   const std::string& daughter, const std::string& family) {
    std::size_t at = from;
    for (std::size_t i = 0; i < line.count; ++i) {
        const auto& part = line.parts[i];
        if (part.kind == 3) return 0;
        if (part.kind == 0) {
            if (!text.holds(part, at)) return 0;
            at += part.size;
        } else {
            const auto& name = part.kind == 1 ? daughter : family;
            if (text.text.compare(at, name.size(), name) != 0) return 0;
            at += name.size();
        }
    }
    return at - from;
}
std::string fillIn(const char* english, const std::vector<std::string>& found,
                   const std::string& daughter, const std::string& family) {
    std::string result;
    for (const char* c = english; *c; ++c) {
        if (*c != '{') { result += *c; continue; }
        const char what = c[1];
        c += 2;
        if (what == 'D' || what == 'F') { // a name of signs only has no letters
            auto name = romaji(what == 'D' ? daughter : family);
            if (name.empty()) name = what == 'D' ? (result.empty() || result == "\"" ? "Your daughter" : "your daughter") : "...";
            result += name;
        }
        else if (static_cast<std::size_t>(what - '1') < found.size()) {
            auto name = plain(found[what - '1']);
            // "The guard", but "Oribu defeated the guard".
            const auto before = result.find_last_not_of(" \"'");
            if (name.rfind("The ", 0) == 0 && before != std::string::npos &&
                std::string_view(".!?:\n").find(result[before]) == std::string_view::npos) name[0] = 't';
            result += name;
        }
    }
    return result;
}
// The game builds some lines out of several pieces: a hit, then its damage.
std::string storyFrom(const Printed& text, std::size_t from, const std::string& daughter,
                      const std::string& family, int pieces) {
    std::vector<std::string> found;
    for (const auto& entry : kStory) {
        found.clear();
        if (!matches(entry.parts, entry.parts + entry.count, text, from, daughter, family, found)) continue;
        // Something unknown in an open place: more likely another sentence.
        if (std::none_of(found.begin(), found.end(), [](const auto& f) { return plain(f) == "something"; }))
            return fillIn(entry.english, found, daughter, family);
    }
    if (pieces == 0) return {};
    for (const auto& entry : kStory) {
        const auto size = begins(entry, text, from, daughter, family);
        if (size < 4 || from + size >= text.text.size()) continue;
        const auto rest = storyFrom(text, from + size, daughter, family, pieces - 1);
        if (!rest.empty()) return fillIn(entry.english, {}, daughter, family) + (rest[0] == '!' ? "" : " ") + rest;
    }
    return {};
}
} // namespace
std::string n3dsStoryFor(const std::string& line, const std::string& daughter,
                         const std::string& family) {
    const auto text = bare(line);
    return text.empty() ? std::string{} : storyFrom(Printed(text), 0, bare(daughter), bare(family), 3);
}
std::string n3dsLetterFor(const std::string& whole, const std::string& daughter,
                          const std::string& family, bool keepLines) {
    std::string result;
    const auto first = bare(daughter), last = bare(family);
    const auto part = [&](const std::string& japanese) {
        // Points inside numbers stay, other punctuation goes.
        std::string text, piece;
        for (std::size_t i = 0; i < japanese.size();) {
            const int size = letterSize(japanese, i);
            if (size == 1 && japanese[i] == '.' && i && japanese[i - 1] >= '0' && japanese[i - 1] <= '9') text += '.';
            else text += bare(japanese.substr(i, size));
            i += size;
        }
        bool number = false;
        const Printed printed(text);
        for (std::size_t at = 0; at < text.size();) {
            const int size = letterSize(text, at);
            std::string digit;
            if (size == 1) digit = text[at];
            else if (text[at] == '\x82' && text[at + 1] >= '\x4f' && text[at + 1] <= '\x58')
                digit = static_cast<char>('0' + text[at + 1] - '\x4f');
            std::size_t length = 0;
            const char* english = nullptr;
            for (const auto& entry : kLetter) // the longest first
                if ((length = begins(entry, printed, at, first, last)) != 0) { english = entry.english; break; }
            if (english) {
                const auto words = fillIn(english, {}, daughter, family);
                if (words[0] == '!') piece += words.substr(1);
                else piece += (piece.empty() ? "" : " ") + words;
                at += length;
                number = false;
            } else {
                if (!digit.empty()) {
                    if (!number && !piece.empty() && piece.back() != '/' && !(digit[0] >= 'a' && digit[0] <= 'z')) piece += ' ';
                    piece += digit;
                    number = true;
                } // else a name in the credits: it is on the top screen
                at += size;
            }
        }
        if (!piece.empty()) result += (result.empty() ? "" : "\n") + piece;
    };
    std::string line;
    for (const char c : whole + (keepLines ? "\n" : "")) {
        if (c == '\r') continue;
        if (c != '\n') line += c;
        else if (keepLines) { part(line); line.clear(); }
    }
    if (!keepLines) part(line);
    return result;
}
void n3dsStoryNotesOpen(const std::string& file) {
    gNotesFile = file;
    gNoted.clear();
    FILE* in = std::fopen(file.c_str(), "rb");
    if (!in) return;
    std::string line;
    for (int c; (c = std::fgetc(in)) != EOF;) {
        if (c == '\n') {
            const auto tab = line.find('\t');
            std::string shape;
            if (tab != std::string::npos)
                for (const char d : line.substr(tab + 1)) if ((d < '0' || d > '9') && d != '\r') shape += d;
            gNoted.insert(std::hash<std::string>{}(shape));
            line.clear();
        } else line += static_cast<char>(c);
    }
    std::fclose(in);
}
void n3dsStoryNotesSave() {
    if (gNotes.empty()) return;
    n3dsAppend(gNotesFile, gNotes);
    gNotes.clear();
    gNotesWaiting = 0;
}

unsigned n3dsMenuNumber() { return gNumber; }
void n3dsSkipPress() {
    if (gMenu.skip && gMenu.items.empty()) gSkip = gDirty = true;
}
bool n3dsSkipOpening(pm2::RetailSession& retail, std::uint64_t hostTick) {
    const auto inOpening = [&] { return retail.view().currentProgram == "OPENING.TXT"; };
    if (!gSkip) return false;
    // Everything the opening does still happens, only without waiting: timers
    // are over, texts are read, and the game's own skip key is pressed.
    const auto start = std::chrono::steady_clock::now();
    while (inOpening() && retail.view().pendingInput == pm2::PendingInputKind::None &&
           std::chrono::steady_clock::now() - start < std::chrono::milliseconds(60)) {
        (void)retail.requestOpeningSkip();
        for (const char* timer : {"PM2_TIMER1_REMAINING", "PM2_TIMER2_REMAINING",
                                  "PM2_TIMER7_REMAINING", "PM2_VSYNC_MAIN_REMAINING"})
            retail.session().setHostNumericVariable(timer, 0);
        if (retail.view().pendingHostWait == pm2::PendingHostWaitKind::UserAck)
            (void)retail.acknowledgeUserWait(retail.screenContext().generation);
        if (!retail.advanceAt(hostTick)) break;
    }
    if (!inOpening() || retail.view().pendingInput != pm2::PendingInputKind::None) gSkip = false;
    return true;
}
void n3dsMenuRelease() {
    gPressed = -1;
    gDirty = true;
}
bool n3dsMenuPicture(const std::uint8_t*& pixels) {
    const bool changed = gDirty;
    if (changed) paint();
    gDirty = false;
    pixels = gPixels.data();
    return changed;
}

// ---- achievements -------------------------------------------------------
namespace {
std::deque<std::pair<std::string, std::string>> gBanners; // heading, name
std::array<std::uint8_t, kBannerW * kBannerH * 4> gBannerPixels;
bool gBannerUp = false, gBannerDirty = false, gChime = false;
std::chrono::steady_clock::time_point gBannerSince;

void paintBanner(const std::string& heading, const std::string& name) {
    // Drawn with the menu's own tools, then copied out of a corner of it.
    fill({0, 0, kBannerW, kBannerH}, kClothDark);
    frame({0, 0, kBannerW, kBannerH}, kGoldDark);
    frame({1, 1, kBannerW - 2, kBannerH - 2}, kGold);
    for (int i = 0; i < 9; ++i) fill({9 + i, i < 3 ? 15 + i : 20 - i, 1, 3}, kGold);
    small(26, 5, heading, kGold);
    small(26, 17, name.substr(0, 27), kWhite);
    for (int y = 0; y < kBannerH; ++y)
        std::memcpy(&gBannerPixels[y * kBannerW * 4], &gPixels[y * kW * 4], kBannerW * 4);
    gDirty = true; // the menu picture is repainted
}
} // namespace

void n3dsAwardsOpen(const std::string& file) { gTracker.open(file); }
void n3dsAwardsShow(int index) {
    gBanners.emplace_back("Achievement", n3dsAward(index).name);
}
void n3dsAwardsUpdate(const pm2::RetailSession* retail) {
    if (!retail) { gTracker.sessionEnded(); return; }
    const auto& runtime = retail->session().runtime();
    const auto earned = gTracker.update(retail->view().currentProgram, [&](const std::string& name) {
        try { return static_cast<int>(runtime.variable(name)); }
        catch (const std::exception&) { return 0; }
    });
    if (earned.empty()) return;
    gDirty = true;
    if (earned.size() > 4) // a save with a long history
        gBanners.emplace_back("Achievements", std::to_string(earned.size()) + " new in the list");
    else
        for (const int index : earned) n3dsAwardsShow(index);
}
bool n3dsTakeChime() {
    const bool chime = gChime;
    gChime = false;
    return chime;
}
const std::uint8_t* n3dsBannerPicture(bool& changed) {
    const auto now = std::chrono::steady_clock::now();
    if (gBannerUp && now - gBannerSince > std::chrono::milliseconds(3500)) gBannerUp = false;
    if (!gBannerUp && !gBanners.empty()) {
        paintBanner(gBanners.front().first, gBanners.front().second);
        gBanners.pop_front();
        gBannerUp = gBannerDirty = gChime = true;
        gBannerSince = now;
    }
    changed = gBannerDirty;
    gBannerDirty = false;
    return gBannerUp ? gBannerPixels.data() : nullptr;
}
