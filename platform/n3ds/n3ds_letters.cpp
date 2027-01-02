#include "n3ds_letters.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "pm2/pc98_vtx_writer.hpp"

namespace {
constexpr int kPictureW = 640, kTop = 40, kLines = 400;
constexpr int kKanjiBytes = 84 * 94 * 18;       // 12 rows of 12 dots
const std::uint8_t* gFont = nullptr;            // then 256 x 12: half-width ones, 6 dots
struct Letter {
    pm2::Pc98GlyphKey key;
    int x, y, width;
    std::array<std::uint16_t, 16> ink; // bit 15: the left dot
};
std::vector<Letter> gLetters;
struct Shown { int letter; std::uint32_t ink, back; bool operator==(const Shown&) const = default; };
std::vector<Shown> gShown;
bool gChanged = false; // letters came or went

void drawn(pm2::Pc98GlyphKey key, const pm2::Pc98GlyphBitmap& glyph, int x, int y, bool thick) {
    if (glyph.height != 16 || (glyph.width != 8 && glyph.width != 16) || x < 2 || y < 2 ||
        x + glyph.width > kPictureW - 2 || y > kLines - 20) return;
    gChanged = true;
    Letter letter{key, x, y, glyph.width, {}};
    bool any = false;
    for (int row = 0; row < 16; ++row) {
        unsigned bits = 0;
        for (int dot = 0; dot < glyph.width; ++dot)
            if (glyph.coverage[row * glyph.width + dot] ||
                (thick && dot + 1 < glyph.width && glyph.coverage[row * glyph.width + dot + 1])) bits |= 0x8000u >> dot;
        letter.ink[row] = static_cast<std::uint16_t>(bits);
        any |= bits != 0;
    }
    // Whatever stood in this place is gone.
    std::erase_if(gLetters, [&](const Letter& l) {
        return l.x < x + glyph.width && l.x + l.width > x && std::abs(l.y - y) < 16; });
    if (!any) return;
    gLetters.push_back(letter);
    if (gLetters.size() > 900) gLetters.erase(gLetters.begin(), gLetters.begin() + 200);
}
void scrolled(int left, int top, int right, int bottom, int lines) {
    std::erase_if(gLetters, [&](Letter& l) {
        if (l.x < left || l.x >= right || l.y < top || l.y >= bottom) return false;
        l.y -= lines;
        return l.y < top;
    });
    gChanged = true;
}
// Gone: something else is there now. Tight: it stands, but there is no room for a higher one.
enum class Place { Gone, Tight, Free };
Place placeOf(const Letter& l, const std::uint32_t* picture, std::uint32_t& ink, std::uint32_t& back) {
    std::uint32_t colors[2]{};
    int count = 0;
    bool haveInk = false;
    const auto flat = [&](std::uint32_t c) { // the ground: one color, or two mixed
        for (int i = 0; i < count; ++i) if (colors[i] == c) return true;
        if (count == 2) return false;
        colors[count++] = c;
        return true;
    };
    for (int row = 0; row < 16; ++row) {
        const auto* line = picture + (kTop + l.y + row) * kPictureW + l.x;
        for (int dot = 0; dot < l.width; ++dot) {
            if (l.ink[row] & (0x8000u >> dot)) {
                if (!haveInk) { ink = line[dot]; haveInk = true; }
                else if (line[dot] != ink) return Place::Gone;
            } else if (!flat(line[dot])) return Place::Gone;
        }
    }
    for (int i = 0; i < count; ++i) if (colors[i] == ink) return Place::Gone;
    if (count == 0) return Place::Gone;
    // Nothing but ground just above and below?
    for (const int row : {-2, -1, 16, 17, 18, 19}) {
        const auto* line = picture + (kTop + l.y + row) * kPictureW + l.x;
        for (int dot = 0; dot < l.width; ++dot) if (!flat(line[dot])) return Place::Tight;
    }
    if (count == 1) colors[1] = colors[0];
    back = (colors[0] & 0x00ff00ff) + (colors[1] & 0x00ff00ff);
    back = (back >> 1 & 0x00ff00ff) |
           ((((colors[0] >> 8 & 0xff) + (colors[1] >> 8 & 0xff)) >> 1) << 8) | 0xff000000u;
    return Place::Free;
}
unsigned rowOf(const Letter& l, int row) { // 12 or 6 dots, bit 15 first; 0xffff: none
    if (l.width == 16) {
        const int high = static_cast<int>(l.key >> 8 & 0xff) - 0x21, low = static_cast<int>(l.key & 0xff) - 0x21;
        if (l.key > 0xffff || high < 0 || high >= 84 || low < 0 || low >= 94) return 0;
        const auto* bytes = gFont + (high * 94 + low) * 18;
        const int at = row * 12;
        const unsigned three = bytes[at / 8] << 16 | bytes[std::min(at / 8 + 1, 17)] << 8 | bytes[std::min(at / 8 + 2, 17)];
        return (three >> (12 - at % 8) & 0xfff) << 4;
    }
    return gFont[kKanjiBytes + (l.key & 0xff) * 12 + row] << 8;
}
bool inFont(const Letter& l) {
    for (int row = 0; row < 12; ++row) if (rowOf(l, row)) return true;
    return false;
}
std::uint32_t mixed(std::uint32_t a, std::uint32_t b, int part) { // part of b, of 256
    const auto one = [&](int shift) {
        const int x = a >> shift & 0xff, y = b >> shift & 0xff;
        return static_cast<std::uint32_t>(x + (y - x) * part / 256) << shift;
    };
    return one(0) | one(8) | one(16) | 0xff000000u;
}
} // namespace

void n3dsLettersStart(const std::uint8_t* font) {
    gFont = font;
    gLetters.clear();
    gShown.clear();
    pm2::pc98LetterDrawn = drawn;
    pm2::pc98TextScrolled = scrolled;
}
bool n3dsLettersAny() { return !gShown.empty(); }

bool n3dsLettersPaint(const std::uint8_t* pixels, int firstRow, int endRow, std::vector<std::uint32_t>& layer) {
    if (!gFont) return false;
    const auto* picture = reinterpret_cast<const std::uint32_t*>(pixels);
    bool look = gChanged;
    for (const auto& l : gLetters) look |= l.y + kTop - 2 < endRow && l.y + kTop + 20 > firstRow;
    if (!look) return false;
    std::vector<Shown> shown;
    std::vector<int> tight, standing;
    for (int i = 0; i < static_cast<int>(gLetters.size()); ++i) {
        Shown s{i, 0, 0};
        const auto place = placeOf(gLetters[i], picture, s.ink, s.back);
        if (place == Place::Gone) continue;
        standing.push_back(i);
        if (place == Place::Free && inFont(gLetters[i])) shown.push_back(s);
        else tight.push_back(i);
    }
    // Rows closer than the higher letters are; this also while the colors fade.
    std::erase_if(shown, [&](const Shown& s) {
        const auto& l = gLetters[s.letter];
        for (const int i : standing) {
            const auto& o = gLetters[i];
            if (o.y == l.y || std::abs(o.y - l.y) >= 20 || o.x >= l.x + l.width || o.x + o.width <= l.x) continue;
            tight.push_back(s.letter);
            return true;
        }
        return false;
    });
    // One line, one kind of letter: where one has no room, its neighbours stay as they are.
    for (std::size_t n = 0; n < tight.size() && !shown.empty(); ++n) {
        const auto& t = gLetters[tight[n]];
        std::erase_if(shown, [&](const Shown& s) {
            const auto& l = gLetters[s.letter];
            if (l.y != t.y || l.x > t.x + t.width + 8 || l.x + l.width + 8 < t.x) return false;
            tight.push_back(s.letter);
            return true;
        });
    }
    if (shown == gShown && !gChanged) return false;
    gChanged = false;
    gShown = std::move(shown);
    layer.assign(kLettersW * kLettersH, 0);
    const auto topOf = [](const Letter& l) { return std::max(0, static_cast<int>(std::lround((l.y - 2) * 0.6))); };
    // First the ground over the old letters, which reach a little into the next cell.
    for (const auto& s : gShown) {
        const auto& l = gLetters[s.letter];
        const int left = std::max(0, static_cast<int>((l.x - 2) * 1.2)), top = topOf(l);
        const int right = std::min(kLettersW, static_cast<int>((l.x + l.width + 2) * 1.2) + 1);
        const int bottom = std::min(kLettersH, std::max(top + 12, static_cast<int>(std::ceil((l.y + 18) * 0.6))));
        for (int y = top; y < bottom; ++y)
            std::fill(layer.begin() + y * kLettersW + left, layer.begin() + y * kLettersW + right, s.back);
    }
    for (const auto& s : gShown) {
        const auto& l = gLetters[s.letter];
        const int top = topOf(l), dots = l.width == 16 ? 12 : 6;
        for (int row = 0; row < 12 && top + row < kLettersH; ++row) {
            const unsigned bits = rowOf(l, row);
            auto* line = layer.data() + (top + row) * kLettersW;
            int cover[24]{}; // how much of each screen dot is ink, of 256
            const float start = l.x * 1.2F;
            const int first = static_cast<int>(start);
            for (int dot = 0; dot < dots; ++dot) {
                if (!(bits & (0x8000u >> dot))) continue;
                const float from = start - first + dot * 1.6F, to = from + 1.6F;
                for (int x = static_cast<int>(from); x < to && x < 24; ++x)
                    cover[x] += static_cast<int>((std::min(to, x + 1.0F) - std::max(from, float(x))) * 256);
            }
            for (int x = 0; x < 24 && first + x < kLettersW; ++x)
                if (cover[x]) line[first + x] = mixed(line[first + x], s.ink, std::min(cover[x], 256));
        }
    }
    return true;
}
