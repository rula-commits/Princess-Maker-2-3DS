#include "n3ds_frame.hpp"

#include <algorithm>
#include <cstring>

#include "pm2/display_palette.hpp"
#include "pm2/game_state_view.hpp"
#include "pm2/pc98_palette.hpp"

namespace {
constexpr int kW = 640, kLines = 400, kTop = 40, kH = 480;
constexpr std::size_t kRow = kW * 4;
std::array<std::uint32_t, 16> colorsOf(const pm2::Pc98PaletteTable& palette) {
    std::array<std::uint32_t, 16> result{};
    for (int i = 0; i < 16; ++i) {
        const auto color = pm2::resolve_source_color(palette, static_cast<std::uint8_t>(i));
        const std::uint8_t bytes[4] = {color.r, color.g, color.b, 255};
        std::memcpy(&result[i], bytes, 4);
    }
    return result;
}
void add(std::string& key, int value) { key += std::to_string(value); key += ','; }
} // namespace

void N3dsFrame::touch(int first, int end) {
    first_ = std::min(first_, std::max(first, 0));
    end_ = std::max(end_, std::min(end, kH));
}
void N3dsFrame::forget() { valid_ = owed_ = false; first_ = 0; end_ = kH; }
void N3dsFrame::drawnOver(int top, int lines) {
    top = std::max(top, 0);
    const int end = std::min(top + lines, kH);
    if (top >= end) return;
    if (overFirst_ >= overEnd_) { overFirst_ = top; overEnd_ = end; }
    else { overFirst_ = std::min(overFirst_, top); overEnd_ = std::max(overEnd_, end); }
    touch(top, end);
}
void N3dsFrame::convert(const pm2::PM2GameStateView& view, int row) {
    const auto* from = view.background.indexedPixels.data() + row * kW;
    std::memcpy(screen_.data() + row * kW, from, kW);
    auto* to = reinterpret_cast<std::uint32_t*>(clean_.pixels.data() + (row + kTop) * kRow);
    for (int x = 0; x < kW; ++x) to[x] = colors_[from[x] & 15];
}

bool N3dsFrame::reuse(const pm2::HostScreenContext& context, pm2::SceneId scene,
                      const pm2::PM2GameStateView& view, int focus, bool plain, pm2::Image& frame) {
    using Kind = pm2::PendingInputKind;
    wanted_.clear();
    first_ = kH;
    end_ = 0;
    const auto refuse = [&] { first_ = 0; end_ = kH; return false; };
    const auto& page = view.background;
    constexpr std::size_t pixels = static_cast<std::size_t>(kW) * kLines;
    const bool saves = context.owner() == pm2::HostScreenOwner::Modal && view.disk.open && page.active;
    if (!plain || (!context.ownsRetail() && !saves) || view.sourceDiskErrorWindowOpen ||
        (view.pendingInput != Kind::NewGameSetup &&
         (!page.active || page.width != kW || page.height != kLines ||
          page.indexedPixels.size() != pixels || page.alpha.size() != pixels))) return refuse();

    // Everything besides the screen memory that the picture depends on.
    bool direct = true; // the picture is the screen memory and nothing else
    std::string key;
    std::array<std::uint32_t, 16> colors;
    if (view.pendingInput == Kind::NewGameSetup) {
        direct = false;
        const auto& s = view.newGameSetup;
        key = "N" + s.familyName + "/" + s.daughterName + "/" + s.nameBuffer + "/";
        for (const int value : {static_cast<int>(s.stage), s.namePrompt, s.guardianAge,
                 int(s.guardianAgeHasInput), s.bloodType, s.daughterBirthday.year,
                 s.daughterBirthday.month, s.daughterBirthday.day, s.guardianBirthday.year,
                 s.guardianBirthday.month, s.guardianBirthday.day, s.calendarStartYear,
                 s.calendarStartMonth, focus, view.pc98DisplayMode}) add(key, value);
        colors = colorsOf(pm2::resolve_pc98_display_palette(view.palette, view.pc98DisplayMode));
    } else {
        pm2::Pc98PaletteTable palette;
        if (saves) {
            palette = pm2::resolve_source_palette(view.palette, view.palette.selectedTarget);
            pm2::applyPc98PaletteOutputMode(palette, view.pc98DisplayMode);
        } else palette = pm2::resolve_pc98_display_palette(view.palette, view.pc98DisplayMode);
        if (!palette.active) return refuse();
        colors = colorsOf(palette);
        if (view.pendingInput == Kind::Dialog && view.sourceSelectorTextRasterized &&
            !view.sourceSelectorFocusLive) { // the engine marks the chosen row
            direct = false;
            key = saves ? "S" : "D";
            add(key, focus);
            add(key, view.pendingOptionCount);
            add(key, static_cast<int>(view.pendingInput));
            if (view.sourceSelectorOrigin) {
                add(key, view.sourceSelectorOrigin->x);
                add(key, view.sourceSelectorOrigin->y);
            }
            key += view.pendingNative;
            for (const auto& option : view.pendingOptions) key += "/" + option;
        }
    }
    wanted_ = direct ? "screen" : key;
    const bool sameColors = colors == colors_;
    const bool sameKind = valid_ && key_ == wanted_;
    if (!direct) {
        const bool sameScreen = view.pendingInput == Kind::NewGameSetup ||
            (screen_.size() == pixels && std::memcmp(screen_.data(), page.indexedPixels.data(), pixels) == 0);
        if (!sameKind || !sameColors || !sameScreen) { colors_ = colors; return refuse(); }
    } else {
        bool all = !sameKind || !sameColors;
        if (clean_.width != kW || clean_.height != kH || !clean_.valid() || screen_.size() != pixels) {
            clean_.width = kW;
            clean_.height = kH;
            clean_.pixels.assign(kRow * kH, 0);
            screen_.assign(pixels, 0);
            all = true;
        }
        if (!sameKind) // the bars above and below
            for (int row = 0; row < kH; row = row == kTop - 1 ? kTop + kLines : row + 1)
                for (int x = 0; x < kW; ++x) std::memcpy(&clean_.pixels[row * kRow + x * 4], "\0\0\0\377", 4);
        if (all) touch(0, kH);
        colors_ = colors;
        for (int row = 0; row < kLines; ++row) {
            const auto* from = page.indexedPixels.data() + row * kW;
            if (!all && std::memcmp(screen_.data() + row * kW, from, kW) == 0) continue;
            std::uint32_t high = 0;
            for (int x = 0; x < kW; x += 4) {
                std::uint32_t four;
                std::memcpy(&four, from + x, 4);
                high |= four;
            }
            if (high & 0xf0f0f0f0U) { forget(); return false; } // the engine reports it
            convert(view, row);
            if (!all) touch(row + kTop, row + kTop + 1);
        }
        key_ = wanted_;
        valid_ = true;
    }
    if (frame.width != kW || frame.height != kH || !frame.valid()) { frame = clean_; touch(0, kH); }
    if (overFirst_ < overEnd_) touch(overFirst_, overEnd_); // take the pointer away
    overFirst_ = overEnd_ = 0;
    if (first_ < end_)
        std::memcpy(frame.pixels.data() + first_ * kRow, clean_.pixels.data() + first_ * kRow,
                    (end_ - first_) * kRow);
    if (!saves) {
        owed_ = true;
        context_ = context;
        scene_ = scene;
    }
    return true;
}

void N3dsFrame::keep(const pm2::PM2GameStateView& view, const pm2::Image& frame) {
    overFirst_ = overEnd_ = 0;
    owed_ = false;
    first_ = 0;
    end_ = kH;
    valid_ = !wanted_.empty() && frame.width == kW && frame.height == kH && frame.valid();
    if (!valid_) return;
    clean_ = frame;
    screen_ = view.background.indexedPixels;
    key_ = wanted_;
}

bool N3dsFrame::owed(pm2::HostScreenContext& context, pm2::SceneId& scene, const pm2::Image*& clean) {
    if (!owed_) return false;
    owed_ = false;
    context = context_;
    scene = scene_;
    clean = &clean_;
    return true;
}
