#pragma once
// Pictures without waste. The engine composes every picture from nothing, with
// several copies of more than a megabyte each. That takes a 3DS far longer than
// a PC. This keeps the last picture: lines that did not change stay, changed
// lines go straight from the game's screen memory to the picture, and the rest
// (menus with a marked row, the name pages) is composed only when it changes.
#include <array>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

#include "pm2/framebuffer.hpp"
#include "pm2/host_screen_context.hpp"
#include "pm2/pm2_renderer.hpp"

namespace pm2 { struct PM2GameStateView; }

class N3dsFrame {
public:
    // True: frame holds the right picture and the engine need not compose it.
    // plain is false while a page of the new-game questions fades.
    bool reuse(const pm2::HostScreenContext& context, pm2::SceneId scene,
               const pm2::PM2GameStateView& view, int focus, bool plain, pm2::Image& frame);
    // After the engine composed a picture that reuse() had refused.
    void keep(const pm2::PM2GameStateView& view, const pm2::Image& frame);
    // A pointer was drawn over these lines of the frame.
    void drawnOver(int top, int lines);
    void forget();
    // Lines of the frame that may differ from the picture before: first, end.
    std::pair<int, int> changed() const { return {first_, end_}; }
    // The engine wants a copy of the last picture before some other screens.
    // True once after reuse() made pictures it has not seen; clean: no pointer.
    bool owed(pm2::HostScreenContext& context, pm2::SceneId& scene, const pm2::Image*& clean);

private:
    void touch(int first, int end);
    void convert(const pm2::PM2GameStateView& view, int row);
    pm2::Image clean_;                    // without the pointer
    std::vector<std::uint8_t> screen_;    // the game's screen memory in clean_
    std::array<std::uint32_t, 16> colors_{};
    std::string key_, wanted_;            // what else the picture depends on
    bool valid_{};
    int first_{}, end_{480};              // for changed()
    int overFirst_{}, overEnd_{};         // lines under the pointer
    bool owed_{};
    pm2::HostScreenContext context_{};
    pm2::SceneId scene_{};
};
// The picture may have changed only here; the next upload looks no further.
void n3dsFrameRows(int first, int end);
