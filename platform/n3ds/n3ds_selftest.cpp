// Checks everything the port itself adds, without any game data.
#include <3ds.h>

#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <string>
#include <vector>

#include "n3ds_menu.hpp"
#include "pm2/fm98.h"
#include "pm2/pc98_save.hpp"
#include "pm2/pc98_text.hpp"
#include "pm2/sdl2_compat.hpp"

void* n3dsStartAudioThread(void (*entry)(void*), void* argument);
void n3dsJoinAudioThread(void* thread);

namespace {
constexpr int kW = 640, kH = 480;

// A made-up PMD tune: one instrument, a short run of notes, no game data.
std::vector<std::uint8_t> makeTune() {
    std::vector<std::uint8_t> notes{0xff, 0, 0xfd, 110};
    for (const std::uint8_t note : {0x40, 0x42, 0x44, 0x45, 0x47, 0x49, 0x4b, 0x50}) {
        notes.push_back(note);
        notes.push_back(24);
    }
    notes.push_back(0x80);
    const unsigned empty = 26 + notes.size();
    std::vector<std::uint8_t> song(1 + empty + 1 + 26);
    auto* base = song.data() + 1;
    const auto word = [&](unsigned at, unsigned value) {
        base[at] = std::uint8_t(value);
        base[at + 1] = std::uint8_t(value >> 8);
    };
    for (unsigned i = 0; i < 12; ++i) word(i * 2, empty);
    word(0, 26);
    word(24, empty + 1);
    std::memcpy(base + 26, notes.data(), notes.size());
    base[empty] = 0x80;
    auto* tone = base + empty + 1;
    for (unsigned i = 0; i < 4; ++i) {
        tone[1 + i] = 1; tone[5 + i] = 16; tone[9 + i] = 31; tone[13 + i] = 4; tone[21 + i] = 0x0f;
    }
    tone[25] = 7;
    return song;
}

struct SoundJob {
    std::recursive_mutex lock;
    std::vector<std::int16_t> pcm;
    double realtime = 0;
};
void renderTune(void* argument) {
    auto& job = *static_cast<SoundJob*>(argument);
    const std::lock_guard guard(job.lock);
    const auto song = makeTune();
    auto* player = pm2_fm98_open(song.data(), song.size(), 32728, 0);
    if (!player) return;
    const auto start = std::chrono::steady_clock::now();
    std::int16_t block[1024];
    while (pm2_fm98_active(player) && job.pcm.size() < 32728U * 2U * 6U) {
        pm2_fm98_render(player, block, 512);
        job.pcm.insert(job.pcm.end(), block, block + 1024);
    }
    const double spent = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
    job.realtime = spent > 0 ? job.pcm.size() / 2 / 32728.0 / spent : 0;
    pm2_fm98_close(player);
}

std::string saveTest() {
    namespace fs = std::filesystem;
    try {
        const fs::path folder = "/3ds/pm2x/selftest", slot = folder / "F100.GNX";
        fs::create_directories(folder);
        pm2::Pc98SaveData data;
        data.raw.clear();
        for (const unsigned gold : {500U, 1234U, 777U}) { // new, then over an old one twice
            data.gold = gold;
            pm2::Pc98SaveFile::write(slot, data);
            if (pm2::Pc98SaveFile::read(slot).gold != gold) return "FAILED: wrong contents";
        }
        int count = 0;
        for (const auto& item : fs::directory_iterator(folder)) { (void)item; ++count; }
        if (count != 2) return "FAILED: leftover files";
        for (const auto& name : {"F100.GNX", "F100.GNX.BAK"}) fs::remove(folder / name);
        fs::remove(folder);
        return "OK";
    } catch (const std::exception& ex) {
        return std::string("FAILED: ") + ex.what();
    }
}

// Made-up copies of the game's menus, to try the big buttons without the game.
N3dsMenu demoMenu(int page, int selected) {
    static const std::vector<std::vector<std::string>> names{
        {"\x83\x58\x83\x50\x83\x57\x83\x85\x81\x5b\x83\x8b", "\x83\x58\x83\x65\x81\x5b\x83\x5e\x83\x58",
         "\x96\xba\x82\xc6\x98\x62\x82\xb7", "\x8c\x92\x8d\x4e\x8a\xc7\x97\x9d",
         "\x83\x76\x83\x8d\x83\x74\x83\x42\x81\x5b\x83\x8b", "\x8a\x58\x82\xc9\x8d\x73\x82\xad",
         "\x82\xa8\x8f\xe9\x82\xd6\x8d\x73\x82\xad", "\x8e\x9d\x82\xbf\x95\xa8",
         "\x8e\xe7\x8c\xec\x90\xaf\x82\xc9\x8b\x46\x82\xe9"},
        {"\x96\xba\x82\xf0\x92\x62\x82\xa6\x82\xe9", "\x96\xba\x82\xf0\x93\xad\x82\xa9\x82\xb9\x82\xe9",
         "\x95\x90\x8e\xd2\x8f\x43\x8d\x73\x82\xc9\x8f\x6f\x82\xb7", "\x8b\x78\x82\xdd\x82\xf0\x82\xa0\x82\xb0\x82\xe9"},
        {"\x82\xcd\x82\xa2", "\x82\xa2\x82\xa2\x82\xa6"},
        {"\x8e\xa9\x91\x52\x89\xc8\x8a\x77", "\x8e\x8d\x95\xb6", "\x90\x5f\x8a\x77", "\x8c\x52\x8a\x77",
         "\x8c\x95\x8f\x70", "\x8a\x69\x93\xac\x8f\x70", "\x96\x82\x96\x40", "\x97\xe7\x96\x40",
         "\x8a\x47\x89\xe6", "\x95\x91\x97\x78"},
        {"\x82\xb1\x82\xf1\x96\x5f", "\x93\xba\x82\xcc\x8c\x95", "\x93\x53\x82\xcc\x92\x5a\x8c\x95",
         "\x93\x53\x82\xcc\x92\xb7\x8c\x95", "\x97\xbc\x8e\xe8\x93\x53\x8c\x95", "\x94\xe7\x82\xcc\x8a\x5a",
         "\x83\x50\x81\x5b\x83\x4c"}};
    N3dsMenu menu;
    if (page == 0) return menu;
    const auto& list = names[page - 1];
    menu.mainMenu = page == 1;
    menu.canGoBack = page != 1;
    menu.cards = page == 5;
    for (std::size_t i = 0; i < list.size(); ++i) {
        N3dsMenuItem item{list[i], n3dsEnglishFor(list[i]),
                          page == 5 ? "Atk+" + std::to_string(3 * i + 3) : "", page >= 4 ? "40G" : "",
                          100 + int(i % 4) * 130, 310 + int(i / 4) * 40, true, int(i) == selected};
        menu.items.push_back(item);
    }
    return menu;
}

struct Canvas {
    std::vector<std::uint8_t> pixels = std::vector<std::uint8_t>(kW * kH * 4);
    void dot(int x, int y, unsigned rgb) {
        if (x < 0 || y < 0 || x >= kW || y >= kH) return;
        auto* p = &pixels[(y * kW + x) * 4];
        p[0] = rgb >> 16; p[1] = rgb >> 8; p[2] = rgb; p[3] = 255;
    }
    void box(int x0, int y0, int w, int h, unsigned rgb) {
        for (int y = y0; y < y0 + h; ++y) for (int x = x0; x < x0 + w; ++x) dot(x, y, rgb);
    }
    void text(int x, int y, const pm2::Pc98GlyphAtlas& font, const std::string& line, unsigned rgb) {
        std::vector<pm2::Pc98TextToken> tokens;
        std::string error;
        if (!pm2::decodePc98Text(line, tokens, error)) return;
        for (const auto& token : tokens) {
            const auto found = font.glyphs.find(token.glyph);
            if (found == font.glyphs.end()) continue;
            const auto& glyph = found->second;
            for (int gy = 0; gy < glyph.height; ++gy)
                for (int gx = 0; gx < glyph.width; ++gx)
                    if (glyph.coverage[gy * glyph.width + gx]) dot(x + gx, y + gy, rgb);
            x += glyph.width;
        }
    }
};
} // namespace

int n3dsSelfTest(const std::string& fontPath) {
    pm2::Pc98GlyphAtlas font;
    std::string fontError;
    const bool hasFont = !fontPath.empty() && pm2::loadPc98JpnFontBmpFile(fontPath, font, fontError);
    const std::string save = saveTest();
    SoundJob job;
    if (void* thread = n3dsStartAudioThread(renderTune, &job)) n3dsJoinAudioThread(thread);

    auto* window = SDL_CreateWindow("", 0, 0, kW, kH, 0);
    auto* renderer = SDL_CreateRenderer(window, -1, 0);
    auto* texture = renderer ? SDL_CreateTexture(renderer, 0, 0, kW, kH) : nullptr;
    if (!texture) { std::fprintf(stderr, "%s\n", SDL_GetError()); return 1; }
    SDL_AudioSpec want{}, got{};
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    const auto device = SDL_OpenAudioDevice(nullptr, 0, &want, &got, 0);
    const std::string sound = device ? "OK" : SDL_GetError();
    if (device) SDL_PauseAudioDevice(device, 0);

    char speed[64];
    std::snprintf(speed, sizeof speed, "%.1f times real time", job.realtime);
    std::fprintf(stderr, "self-test: font=%s save=%s sound=%s synth=%s samples=%u\n",
                 hasFont ? "OK" : "missing", save.c_str(), sound.c_str(), speed,
                 static_cast<unsigned>(job.pcm.size() / 2));

    std::size_t played = 0;
    int px = 320, py = 240, frames = 0;
    unsigned fps = 0;
    bool left = false, right = false;
    int page = 0, selected = -1;
    N3dsMenu menu;
    std::string key = "-";
    auto mark = std::chrono::steady_clock::now();
    Canvas canvas;
    for (bool running = true; running;) {
        SDL_Event ev{};
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_QUIT) running = false;
            if (ev.type == SDL_MOUSEMOTION) { px = ev.motion.x; py = ev.motion.y; }
            if (ev.type == SDL_MOUSEBUTTONDOWN) {
                if (ev.button.button == SDL_BUTTON_RIGHT && page) page = 0;
                for (std::size_t i = 0; i < menu.items.size(); ++i)
                    if (menu.items[i].frameX == ev.button.x && menu.items[i].frameY == ev.button.y)
                        selected = static_cast<int>(i);
            }
            if (ev.type == SDL_MOUSEBUTTONDOWN || ev.type == SDL_MOUSEBUTTONUP)
                (ev.button.button == SDL_BUTTON_LEFT ? left : right) = ev.type == SDL_MOUSEBUTTONDOWN;
            if (ev.type == SDL_KEYDOWN) {
                const auto sym = ev.key.keysym.sym;
                key = sym == SDLK_UP ? "up" : sym == SDLK_DOWN ? "down" : sym == SDLK_LEFT ? "left"
                    : sym == SDLK_RIGHT ? "right" : sym == SDLK_RETURN ? "A" : sym == SDLK_ESCAPE ? "B"
                    : sym == SDLK_F3 ? "X" : sym == SDLK_PLUS ? "SELECT" : "START";
                if (sym == SDLK_ESCAPE) running = false;
                if (sym == SDLK_RETURN) played = 0;
                if (sym == SDLK_F3 && page == 0) n3dsAwardsShow(68); // banner and chime
                if (sym == SDLK_F3) { page = (page + 1) % 6; selected = -1; }
            }
        }
        canvas.box(0, 0, kW, kH, 0x000000);
        canvas.box(0, 40, kW, 400, 0x203058);
        canvas.box(0, 40, 40, 40, 0xff4040);
        canvas.box(600, 40, 40, 40, 0x40ff40);
        canvas.box(0, 400, 40, 40, 0x4040ff);
        canvas.box(600, 400, 40, 40, 0xffff40);
        const auto line = [&](int row, const std::string& words) {
            canvas.text(64, 64 + row * 24, font, words, 0xffffff);
        };
        line(0, "PM2X self-test.  B leaves, A plays the tune, Y zooms.");
        line(1, std::string("Font: ") + "\x93\xfa\x96\x7b\x8c\xea \x82\xa0\x82\xa2\x82\xa4");
        line(2, "Save over an old file: " + save);
        line(3, "Sound: " + sound);
        line(4, std::string("FM synthesis: ") + speed);
        line(5, "Frames per second: " + std::to_string(fps));
        line(6, "Last key: " + key + (left ? "  [left click]" : "") + (right ? "  [right click]" : ""));
        line(7, "Pointer: " + std::to_string(px) + ", " + std::to_string(py));
        line(8, "X: try the bottom-screen menus" +
            (selected >= 0 && page ? "   Chosen: " + n3dsEnglishFor(menu.items[selected].japanese)
                                   : std::string()));
        menu = demoMenu(page, selected);
        n3dsShowMenu(menu, &font);
        line(9, "If the top screen looks stretched, press L+R+Y.");
        canvas.box(px - 12, py - 1, 25, 3, left ? 0xff4040 : right ? 0x40ff40 : 0xffffff);
        canvas.box(px - 1, py - 12, 3, 25, left ? 0xff4040 : right ? 0x40ff40 : 0xffffff);
        SDL_UpdateTexture(texture, nullptr, canvas.pixels.data(), kW * 4);
        SDL_RenderPresent(renderer);
        while (device && played < job.pcm.size() && SDL_GetQueuedAudioSize(device) < 8192) {
            const auto count = std::min<std::size_t>(1024, job.pcm.size() - played);
            if (SDL_QueueAudio(device, job.pcm.data() + played, count * 2) != 0) break;
            played += count;
        }
        ++frames;
        const auto now = std::chrono::steady_clock::now();
        if (now - mark > std::chrono::seconds(1)) { fps = frames; frames = 0; mark = now; }
    }
    if (device) SDL_CloseAudioDevice(device);
    SDL_DestroyTexture(texture);
    SDL_DestroyRenderer(renderer);
    return 0;
}
