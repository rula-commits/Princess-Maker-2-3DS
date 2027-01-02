#pragma once
// Bottom-screen menus. The game's own selector stays in charge: a tap on a big
// button becomes a click on the matching option of the real menu.
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace pm2 {
class RetailSession;
struct Pc98GlyphAtlas;
struct PresentationInputViewport;
struct PM2GameStateView;
struct HostScreenContext;
}

struct N3dsMenuItem {
    std::string japanese;   // PC-98 (Shift-JIS) text
    std::string english;
    std::string effect;     // shop cards: what it does, in English
    std::string price;
    int frameX{}, frameY{}; // where a click selects it, in the 640x480 frame
    int group{};            // birthdays: which month
    bool enabled{true};
    bool selected{};
    std::string spokenEffect; // the game's own words for effect
    std::string said;       // for the voice, where it is more than the Japanese
};
struct N3dsMenu {
    std::vector<N3dsMenuItem> items; // empty: no menu, show the game picture
    bool mainMenu{};
    bool keys{};            // entering a name: 60 letters, Done, Delete
    bool months{};          // choosing a birthday: first the month, then the day
    bool numbers{};         // entering an age
    bool slots{};           // the ten saves
    bool skip{};            // no items: a "skip the opening" button under the picture
    bool notice{};          // a message from the save screen: one big button
    std::vector<std::string> said;       // for the voice: the text on show, line by line
    std::vector<std::string> saidStats;  // the same for a whole page of values
    std::string asked;      // the same for a question that only the English has
    std::string story;      // English for the text on show, one line each
    std::vector<std::pair<std::string, std::string>> stats; // status windows, in English
    int sceneX{}, sceneY{}, sceneW{}, sceneH{}; // the window of a job's or lesson's
                            // moving picture in the 640x480 frame; W is 0 without one
    std::string question;   // English title
    std::string typed;      // what was entered so far (Shift-JIS)
    bool cards{};           // shop goods and belongings: fewer, taller buttons
    int firstId{};          // tells the game's own pages apart
    bool canGoBack{};
    bool backIsRightClick{true};
    int backX{}, backY{};
    int previousX{-1}, previousY{}, nextX{-1}, nextY{}; // pages, when present
};

// Reads the open menu, if it is one that fits big buttons.
N3dsMenu n3dsReadMenu(const pm2::PM2GameStateView& view,
                      const pm2::HostScreenContext& context,
                      const pm2::PresentationInputViewport& viewport,
                      int focusedId, bool backDisabled,
                      int saving = -1); // save list: 1 saving, 0 loading, -1 unknown
std::string n3dsEnglishFor(const std::string& japanese);
// "攻撃+12 戦技-2" in Shift-JIS becomes "Atk+12 Skill-2"; empty when unknown.
std::string n3dsEffectFor(const std::string& japanese);

// Called by the game loop.
void n3dsShowMenu(const pm2::RetailSession* retail, int focusedId,
                  const pm2::PresentationInputViewport& viewport,
                  const pm2::Pc98GlyphAtlas* glyphs);
void n3dsShowMenu(N3dsMenu menu, const pm2::Pc98GlyphAtlas* glyphs);

// Called by the screen and touch layer.
struct N3dsMenuClick { bool valid{}; bool right{}; int x{}, y{}; };
bool n3dsMenuCovers(int touchX, int touchY);       // does this touch belong to us?
N3dsMenuClick n3dsMenuPress(int touchX, int touchY);
void n3dsMenuRelease();
unsigned n3dsMenuNumber();  // changes whenever another page of buttons appears
void n3dsSkipPress();       // SELECT: same as the "skip the opening" button
// Runs the opening to its end at once, if the player asked for it.
bool n3dsSkipOpening(pm2::RetailSession& retail, std::uint64_t hostTick);
bool n3dsMenuVisible();
// Without a menu: the first row of the 320x240 picture to lay over the game's
// own (the story in English, the skip button); 240 when there is nothing.
int n3dsOverlayTop();
// Where the moving picture of a job or lesson is in the 640x480 frame, if one is
// to be shown alone above the text instead of the whole small picture.
bool n3dsScene(int& x, int& y, int& w, int& h);
// Story text. English for one line of the game's text, or empty.
std::string n3dsStoryFor(const std::string& line, const std::string& daughter,
                         const std::string& family);
// The same for a whole scrolling page; keepLines: a list, not running text.
std::string n3dsLetterFor(const std::string& whole, const std::string& daughter,
                          const std::string& family, bool keepLines);
// Lines still without English are noted in this file, once each.
void n3dsStoryNotesOpen(const std::string& file);
void n3dsStoryNotesSave();
// Achievements: progress is read from the game; see n3ds_awards.hpp.
void n3dsAwardsOpen(const std::string& file);
void n3dsAwardsUpdate(const pm2::RetailSession* retail);
void n3dsAwardsShow(int index);                    // queue a banner (self-test)
bool n3dsTakeChime();                              // true once per banner
// 192x34 RGBA banner; null when none is up. changed: upload it again.
const std::uint8_t* n3dsBannerPicture(bool& changed);
constexpr int kBannerW = 192, kBannerH = 34;

// 320x240 RGBA; returns true when it changed since the last call.
bool n3dsMenuPicture(const std::uint8_t*& pixels);
