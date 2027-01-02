// The slice of SDL2 that native_main.cpp and sdl_audio.cpp use, on libctru.
// Bottom screen: the whole 640x480 host frame at half size, so a touch at
// (x,y) is exactly frame position (2x,2y). Top screen: the 640x400 picture
// fitted to the screen, or a 1:1 window that follows the pointer.
#include <3ds.h>
#include <citro2d.h>

#include <algorithm>
#include <cmath>
#include <array>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>

#include "n3ds_frame.hpp"
#include "n3ds_letters.hpp"
#include "n3ds_menu.hpp"
#include "n3ds_voice.hpp"
#include "pm2/sdl2_compat.hpp"

struct SDL_Window { int unused; };
struct SDL_Renderer { int unused; };
struct SDL_Texture { int unused; };

extern "C" const u8 gSmallLetters[];
__asm__(".section .rodata\n.balign 4\n.global gSmallLetters\ngSmallLetters:\n"
        ".incbin \"platform/n3ds/letters.bin\"\n.balign 4\n.text\n");

namespace {
constexpr int kFrameW = 640, kFrameH = 480, kPictureY = 40, kPictureH = 400;
constexpr int kTexW = 1024, kTexH = 512;

SDL_Window gWindow;
SDL_Renderer gRenderer;
SDL_Texture gTextureHandle;
char gError[160] = "";

C3D_Tex gTex, gMenuTex, gLetterTex;
u32* gStaging = nullptr;
u32* gMenuStaging = nullptr;
u32* gLetterStaging = nullptr; // sharp letters for the top screen; none: too little memory
constexpr int kLetterTexW = 1024, kLetterTexH = 256;
constexpr int kMenuTexW = 512, kMenuTexH = 256;
C3D_RenderTarget* gTop = nullptr;
C3D_RenderTarget* gBottom = nullptr;
bool gZoom = false;
bool gVideoUp = false;
bool gSharp = true;        // 800-dot top screen
bool gSwitchSharp = false; // requested with L+R+Y

std::deque<SDL_Event> gEvents;
bool gPumped = false;
bool gQuitSent = false;
float gPointerX = 320.0F, gPointerY = 240.0F;
bool gMenuTouch = false, gMenuLeft = false, gMenuRight = false;
bool gLeftHeld = false, gRightHeld = false;

int fail(const char* text) {
    std::snprintf(gError, sizeof gError, "%s", text);
    return -1;
}

void pushKey(SDL_Keycode sym, bool down) {
    SDL_Event ev{};
    ev.type = down ? SDL_KEYDOWN : SDL_KEYUP;
    ev.key.state = down;
    ev.key.keysym.sym = sym;
    ev.key.keysym.scancode = sym & 0x1ff; // distinct per mapped key
    gEvents.push_back(ev);
}

void pushMotion() {
    SDL_Event ev{};
    ev.type = SDL_MOUSEMOTION;
    ev.motion.x = static_cast<int>(gPointerX);
    ev.motion.y = static_cast<int>(gPointerY);
    gEvents.push_back(ev);
}

void pushButton(Uint8 button, bool down) {
    SDL_Event ev{};
    ev.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP;
    ev.button.button = button;
    ev.button.state = down;
    ev.button.clicks = 1;
    ev.button.x = static_cast<int>(gPointerX);
    ev.button.y = static_cast<int>(gPointerY);
    gEvents.push_back(ev);
}

struct KeyMap { u32 pad; SDL_Keycode sym; };
constexpr KeyMap kKeys[] = {
    {KEY_DUP, SDLK_UP}, {KEY_DDOWN, SDLK_DOWN},
    {KEY_DLEFT, SDLK_LEFT}, {KEY_DRIGHT, SDLK_RIGHT},
    {KEY_A, SDLK_RETURN}, {KEY_B, SDLK_ESCAPE},
    {KEY_X, SDLK_F3},          // hold to run text fast
    {KEY_SELECT, SDLK_PLUS},   // skips the opening when the game accepts it
    {KEY_START, SDLK_SPACE},
};

// The screens are drawn 10 to 30 times a second, and a light tap can be shorter
// than that. So a small thread reads the buttons and the touch screen 250 times
// a second and keeps every change, in order, for the next picture.
struct Change { u32 down, up; touchPosition touch; u64 time; };
constexpr int kChanges = 64;
LightLock gInputLock;
Change gChanges[kChanges];
int gChangeCount = 0;
u32 gRawHeld = 0;
circlePosition gStick{};
touchPosition gTouchNow{}, gTouchFirst{};
bool gTouchOn = false, gTouchSeen = false;
int gTouchLost = 0;
Thread gInputThread = nullptr;
volatile bool gInputRun = false;
bool gInputReady = false;

void note(u32 down, u32 up, const touchPosition& touch) { // gInputLock is held
    // When full, drop only new presses: a release must never be lost.
    if (gChangeCount >= kChanges - 16) down = 0;
    if ((down | up) == 0 || gChangeCount >= kChanges) return;
    gChanges[gChangeCount++] = {down, up, touch, osGetTime()};
}
void sampleInput() {
    hidScanInput();
    u32 held = hidKeysHeld();
    touchPosition touch{};
    hidTouchRead(&touch);
    LightLock_Lock(&gInputLock);
    hidCircleRead(&gStick);
    const bool contact = (held & KEY_TOUCH) != 0;
    held &= ~KEY_TOUCH;
    note(held & ~gRawHeld, gRawHeld & ~held, touch);
    gRawHeld = held;
    if (contact) {
        // The very first reading of a light touch is the least exact: use the
        // second one for the place, when there is one.
        if (gTouchSeen && !gTouchOn) { gTouchOn = true; note(KEY_TOUCH, 0, touch); }
        if (!gTouchSeen) gTouchFirst = touch;
        gTouchSeen = true;
        gTouchLost = 0;
        gTouchNow = touch;
    } else if (gTouchSeen && !gTouchOn) {
        note(KEY_TOUCH, 0, gTouchFirst);
        note(0, KEY_TOUCH, gTouchFirst);
        gTouchNow = gTouchFirst;
        gTouchSeen = false;
    } else if (gTouchOn && ++gTouchLost >= 5) { // a light touch may flicker
        gTouchOn = gTouchSeen = false;
        note(0, KEY_TOUCH, gTouchNow);
    }
    LightLock_Unlock(&gInputLock);
}
void inputLoop(void*) {
    while (gInputRun) {
        svcSleepThread(4000000);
        if (aptIsActive()) sampleInput();
    }
}
void startInput() {
    if (gInputReady) return;
    LightLock_Init(&gInputLock);
    gChangeCount = 0;
    gRawHeld = 0;
    gTouchOn = gTouchSeen = false;
    gInputReady = gInputRun = true;
    gInputThread = threadCreate(inputLoop, nullptr, 8 * 1024, 0x2C, -2, false);
}
void stopInput() {
    gInputRun = false;
    if (gInputThread) {
        threadJoin(gInputThread, U64_MAX);
        threadFree(gInputThread);
    }
    gInputThread = nullptr;
    gInputReady = false;
}

u32 gHeld = 0;             // as far as the game has been told
u64 gMenuShownAt = 0;      // when the present menu appeared on the screen
unsigned gShownMenu = 0;
void apply(const Change& change) {
    const u32 down = change.down, up = change.up;
    gHeld = (gHeld | down) & ~up;
    if (down & KEY_Y) {
        if ((gHeld & (KEY_L | KEY_R)) == (KEY_L | KEY_R)) gSwitchSharp = true;
        else gZoom = !gZoom;
    }
    if (down & KEY_SELECT) n3dsSkipPress();
    for (const auto& key : kKeys) {
        if (down & key.pad) pushKey(key.sym, true);
        if (up & key.pad) pushKey(key.sym, false);
    }
    bool moved = false;
    if (down & KEY_TOUCH) {
        // A touch belongs to whatever was under it when it began, even if
        // the menu opens or closes before the finger lifts.
        const bool stale = change.time < gMenuShownAt; // meant for the page before
        gMenuTouch = stale || n3dsMenuCovers(change.touch.px, change.touch.py);
        if (gMenuTouch && !stale) {
            const auto click = n3dsMenuPress(change.touch.px, change.touch.py);
            gMenuLeft = click.valid && !click.right;
            gMenuRight = click.valid && click.right;
            if (gMenuLeft) {
                gPointerX = static_cast<float>(click.x);
                gPointerY = static_cast<float>(click.y);
                moved = true;
            }
        }
    }
    if (gMenuTouch && (up & KEY_TOUCH)) {
        gMenuTouch = gMenuLeft = gMenuRight = false;
        n3dsMenuRelease();
    }
    const bool touching = (gHeld & KEY_TOUCH) && !gMenuTouch;
    if (touching && (down & KEY_TOUCH)) {
        gPointerX = change.touch.px * 2.0F;
        gPointerY = std::clamp(change.touch.py * 2.0F, float(kPictureY),
                               float(kPictureY + kPictureH - 1));
        moved = true;
    }
    if (moved) pushMotion();
    const bool left = touching || gMenuLeft || (gHeld & (KEY_L | KEY_ZL)) != 0;
    const bool right = gMenuRight || (gHeld & (KEY_R | KEY_ZR)) != 0;
    if (left != gLeftHeld) pushButton(SDL_BUTTON_LEFT, left);
    if (right != gRightHeld) pushButton(SDL_BUTTON_RIGHT, right);
    gLeftHeld = left;
    gRightHeld = right;
}

void pump() {
    if (!aptMainLoop()) {
        if (!gQuitSent) {
            SDL_Event ev{};
            ev.type = SDL_QUIT;
            gEvents.push_back(ev);
            gQuitSent = true;
        }
        return;
    }
    startInput();
    if (!gInputThread) sampleInput(); // no thread: at least once a picture

    LightLock_Lock(&gInputLock);
    int used = 0;
    u32 pressed = 0;
    while (used < gChangeCount) {
        // A press and its release never arrive with the same picture: the
        // game has to see the button held down.
        if (gChanges[used].up & pressed) break;
        pressed |= gChanges[used].down;
        apply(gChanges[used++]);
    }
    gChangeCount -= used;
    std::memmove(gChanges, gChanges + used, gChangeCount * sizeof gChanges[0]);
    const bool settled = gChangeCount == 0;
    const circlePosition stick = gStick;
    const touchPosition touch = gTouchNow;
    LightLock_Unlock(&gInputLock);

    // Circle pad moves the pointer; gentle near the centre, quick at the rim.
    const float sx = stick.dx / 150.0F, sy = -stick.dy / 150.0F;
    const float size = sx * sx + sy * sy;
    bool moved = false;
    if (size > 0.03F && !(gHeld & KEY_TOUCH)) {
        const float speed = 2.0F + 7.0F * std::min(size, 1.0F);
        gPointerX = std::clamp(gPointerX + sx * speed, 0.0F, float(kFrameW - 1));
        gPointerY = std::clamp(gPointerY + sy * speed, float(kPictureY),
                               float(kPictureY + kPictureH - 1));
        moved = true;
    }
    if (settled && (gHeld & KEY_TOUCH) && !gMenuTouch) { // dragging
        const float x = touch.px * 2.0F;
        const float y = std::clamp(touch.py * 2.0F, float(kPictureY),
                                   float(kPictureY + kPictureH - 1));
        moved = moved || x != gPointerX || y != gPointerY;
        gPointerX = x;
        gPointerY = y;
    }
    if (moved) pushMotion();
}

// How fast pictures were drawn, for log.txt.
u64 gLastPresent = 0, gPresentTime = 0;
u32 gPresents = 0, gSlowest = 0, gSlow = 0;
void countPresent() {
    const u64 now = osGetTime();
    if (gLastPresent && now - gLastPresent < 2000) { // longer: HOME or loading
        const u32 took = static_cast<u32>(now - gLastPresent);
        gPresentTime += took;
        ++gPresents;
        gSlowest = std::max(gSlowest, took);
        gSlow += took > 100;
    }
    gLastPresent = now;
    if (gShownMenu != n3dsMenuNumber()) {
        gShownMenu = n3dsMenuNumber();
        gMenuShownAt = now;
    }
}

void drawPart(float srcX, float srcY, float srcW, float srcH,
              float dstX, float dstY, float dstW, float dstH, float opacity = 1.0F) {
    const Tex3DS_SubTexture sub{
        static_cast<u16>(srcW), static_cast<u16>(srcH),
        srcX / kTexW, 1.0F - srcY / kTexH,
        (srcX + srcW) / kTexW, 1.0F - (srcY + srcH) / kTexH};
    const C2D_Image image{&gTex, &sub};
    C2D_ImageTint tint;
    C2D_AlphaImageTint(&tint, opacity);
    C2D_DrawImageAt(image, dstX, dstY, 0.0F, opacity < 1.0F ? &tint : nullptr, dstW / srcW, dstH / srcH);
}
// The whole picture, smaller. The game mixes colors from rows, columns and dots of
// two colors. Shrunk plainly, 5 rows to 3, those turn into wide stripes. Four copies,
// one dot apart both ways, averaged: each screen dot then holds as much of the one
// color as of the other.
//
// That softens edges, so they are sharpened after: a wider average of the same kind,
// which has no stripes either, is taken away, and the picture added again. Taking away
// comes first because the screen cannot hold more than white.
void blendWith(GPU_BLENDEQUATION equation, GPU_BLENDFACTOR below) {
    C2D_Flush(); // what was drawn so far keeps the blending from before
    C3D_AlphaBlend(equation, equation, GPU_SRC_ALPHA, below, GPU_SRC_ALPHA, below);
}
void drawWhole(float dstX, float dstY, float dstW, float dstH) {
    constexpr float kSharpen = 0.5F;
    const auto copy = [&](int i, float away, float opacity) {
        drawPart(i & 2 ? away : -away, kPictureY + (i & 1 ? away : -away),
                 kFrameW, kPictureH, dstX, dstY, dstW, dstH, opacity);
    };
    for (int i = 0; i < 4; ++i) copy(i, 0.5F, 1.0F / float(i + 1));
    blendWith(GPU_BLEND_REVERSE_SUBTRACT, GPU_ONE);
    for (int i = 0; i < 4; ++i) copy(i, 1.5F, kSharpen / 4);
    blendWith(GPU_BLEND_ADD, GPU_ONE);
    for (int i = 0; i < 4; ++i) copy(i, 0.5F, kSharpen / 4);
    blendWith(GPU_BLEND_ADD, GPU_ONE_MINUS_SRC_ALPHA);
}

// Dot for dot on the 800-dot screen.
void drawLetters() {
    constexpr Tex3DS_SubTexture sub{kLettersW, kLettersH, 0.0F, 1.0F,
        float(kLettersW) / kLetterTexW, 1.0F - float(kLettersH) / kLetterTexH};
    C2D_DrawImageAt(C2D_Image{&gLetterTex, &sub}, 8, 0, 0.0F, nullptr, 0.5F, 1.0F);
}
void paintLetters(const void* pixels, int firstRow, int endRow) {
    static std::vector<std::uint32_t> layer;
    if (!gLetterStaging ||
        !n3dsLettersPaint(static_cast<const u8*>(pixels), firstRow, endRow, layer)) return;
    for (int y = 0; y < kLettersH; ++y)
        for (int x = 0; x < kLettersW; ++x)
            gLetterStaging[y * kLetterTexW + x] = __builtin_bswap32(layer[y * kLettersW + x]);
    GSPGPU_FlushDataCache(gLetterStaging, kLetterTexW * kLettersH * 4);
    C3D_SyncDisplayTransfer(
        gLetterStaging, GX_BUFFER_DIM(kLetterTexW, kLetterTexH), static_cast<u32*>(gLetterTex.data),
        GX_BUFFER_DIM(kLetterTexW, kLetterTexH),
        GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(1) | GX_TRANSFER_RAW_COPY(0) |
            GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) |
            GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8) |
            GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
}

void drawMenu(float x, float y, float w, float h) {
    const Tex3DS_SubTexture sub{
        static_cast<u16>(w), static_cast<u16>(h), x / kMenuTexW, 1.0F - y / kMenuTexH,
        (x + w) / kMenuTexW, 1.0F - (y + h) / kMenuTexH};
    const C2D_Image image{&gMenuTex, &sub};
    C2D_DrawImageAt(image, x, y, 0.0F, nullptr, 1.0F, 1.0F);
}
constexpr int kChimeRate = 32728;
ndspWaveBuf gChimeWave;
s16* gChimeSound = nullptr;
// Three rising bell notes, made here: the game's own sounds are left alone.
void playChime() {
    if (!gChimeSound || gChimeWave.status == NDSP_WBUF_QUEUED ||
        gChimeWave.status == NDSP_WBUF_PLAYING) return;
    ndspChnWaveBufAdd(1, &gChimeWave);
}
void makeChime() {
    constexpr int length = kChimeRate * 9 / 10;
    gChimeSound = static_cast<s16*>(linearAlloc(length * sizeof(s16)));
    if (!gChimeSound) return;
    constexpr float notes[3] = {1046.5F, 1318.5F, 1568.0F};
    for (int i = 0; i < length; ++i) {
        float value = 0;
        for (int n = 0; n < 3; ++n) {
            const float t = (i - n * kChimeRate / 9) / float(kChimeRate);
            if (t < 0) continue;
            const float fade = std::exp(-6.0F * t) * std::min(1.0F, t * 400.0F);
            value += fade * (std::sin(6.2831853F * notes[n] * t) +
                             0.3F * std::sin(6.2831853F * 2.0F * notes[n] * t));
        }
        gChimeSound[i] = static_cast<s16>(value * 5000.0F);
    }
    DSP_FlushDataCache(gChimeSound, length * sizeof(s16));
    gChimeWave = {};
    gChimeWave.data_vaddr = gChimeSound;
    gChimeWave.nsamples = length;
    ndspChnReset(1);
    ndspChnSetRate(1, kChimeRate);
    ndspChnSetFormat(1, NDSP_FORMAT_MONO_PCM16);
    float mix[12]{0.8F, 0.8F};
    ndspChnSetMix(1, mix);
}

bool gBannerShown = false;
void uploadMenu() {
    bool bannerChanged = false;
    const auto* banner = n3dsBannerPicture(bannerChanged);
    gBannerShown = banner != nullptr;
    if (n3dsTakeChime()) playChime();
    if (banner && bannerChanged)
        for (int y = 0; y < kBannerH; ++y)
            for (int x = 0; x < kBannerW; ++x) {
                u32 value;
                std::memcpy(&value, banner + (y * kBannerW + x) * 4, 4);
                gMenuStaging[y * kMenuTexW + 320 + x] = __builtin_bswap32(value);
            }
    const std::uint8_t* pixels = nullptr;
    if (!n3dsMenuPicture(pixels) && !bannerChanged) return;
    for (int y = 0; y < 240; ++y)
        for (int x = 0; x < 320; ++x) {
            u32 value;
            std::memcpy(&value, pixels + (y * 320 + x) * 4, 4);
            gMenuStaging[y * kMenuTexW + x] = __builtin_bswap32(value);
        }
    GSPGPU_FlushDataCache(gMenuStaging, kMenuTexW * 240 * 4);
    C3D_SyncDisplayTransfer(
        gMenuStaging, GX_BUFFER_DIM(kMenuTexW, kMenuTexH), static_cast<u32*>(gMenuTex.data),
        GX_BUFFER_DIM(kMenuTexW, kMenuTexH),
        GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(1) | GX_TRANSFER_RAW_COPY(0) |
            GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) |
            GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8) |
            GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
}

// ---- sound: a queue of ndsp wave buffers -------------------------------
constexpr int kBuffers = 12;
constexpr std::size_t kBufferBytes = 2048U * 4U;
std::array<ndspWaveBuf, kBuffers> gWave;
u8* gWaveMemory = nullptr;
bool gAudioUp = false;
} // namespace

void n3dsLogSpeed() {
    if (gPresents)
        std::fprintf(stderr, "speed: %lu pictures, %lu a second, slowest %lu ms, %lu over 100 ms\n",
                     static_cast<unsigned long>(gPresents),
                     static_cast<unsigned long>(gPresents * 1000ULL / std::max<u64>(gPresentTime, 1)),
                     static_cast<unsigned long>(gSlowest), static_cast<unsigned long>(gSlow));
    gPresents = gSlowest = gSlow = 0;
    gPresentTime = gLastPresent = 0;
}

extern "C" {
int SDL_Init(Uint32) { return 0; }
int SDL_InitSubSystem(Uint32) { return 0; }
void SDL_Quit(void) {}
const char* SDL_GetError(void) { return gError; }
int SDL_setenv(const char* name, const char* value, int overwrite) {
    return setenv(name, value, overwrite);
}

SDL_Window* SDL_CreateWindow(const char*, int, int, int, int, Uint32) { return &gWindow; }
void SDL_DestroyWindow(SDL_Window*) {}
void SDL_GetWindowSize(SDL_Window*, int* w, int* h) { *w = kFrameW; *h = kFrameH; }
int SDL_ShowCursor(int) { return 0; }
SDL_Window* SDL_GetMouseFocus(void) { return &gWindow; }
Uint32 SDL_GetMouseState(int* x, int* y) {
    *x = static_cast<int>(gPointerX);
    *y = static_cast<int>(gPointerY);
    return 0;
}
void SDL_RenderWindowToLogical(SDL_Renderer*, int x, int y, float* lx, float* ly) {
    *lx = static_cast<float>(x);
    *ly = static_cast<float>(y);
}

SDL_Renderer* SDL_CreateRenderer(SDL_Window*, int, Uint32) {
    if (gVideoUp) return &gRenderer;
    // The start-up text console leaves a 16-bit, single-buffered screen.
    gfxSetScreenFormat(GFX_TOP, GSP_BGR8_OES);
    gfxSetDoubleBuffering(GFX_TOP, true);
    APT_CheckNew3DS(&gSharp); // the old 2DS has no 800-dot mode
    gfxSetWide(gSharp);
    if (!C3D_Init(C3D_DEFAULT_CMDBUF_SIZE) || !C2D_Init(64)) {
        fail("graphics start-up failed");
        return nullptr;
    }
    C2D_Prepare();
    gTop = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    gBottom = C2D_CreateScreenTarget(GFX_BOTTOM, GFX_LEFT);
    gVideoUp = gTop && gBottom;
    if (!gVideoUp) fail("no video memory for the screens");
    return gVideoUp ? &gRenderer : nullptr;
}
void SDL_DestroyRenderer(SDL_Renderer*) {
    stopInput();
    if (!gVideoUp) return;
    C2D_Fini();
    C3D_Fini();
    gfxSetWide(false);
    gVideoUp = false;
}
SDL_Texture* SDL_CreateTexture(SDL_Renderer*, Uint32, int, int, int) {
    gStaging = static_cast<u32*>(linearAlloc(kTexW * kTexH * 4));
    if (!gStaging || !C3D_TexInit(&gTex, kTexW, kTexH, GPU_RGBA8)) {
        fail("no memory for the picture");
        return nullptr;
    }
    gMenuStaging = static_cast<u32*>(linearAlloc(kMenuTexW * kMenuTexH * 4));
    if (!gMenuStaging || !C3D_TexInit(&gMenuTex, kMenuTexW, kMenuTexH, GPU_RGBA8)) {
        fail("no memory for the menus");
        return nullptr;
    }
    std::memset(gMenuStaging, 0, kMenuTexW * kMenuTexH * 4);
    C3D_TexSetFilter(&gMenuTex, GPU_NEAREST, GPU_NEAREST);
    std::memset(gStaging, 0, kTexW * kTexH * 4);
    gLetterStaging = static_cast<u32*>(linearAlloc(kLetterTexW * kLetterTexH * 4));
    if (gLetterStaging && !C3D_TexInit(&gLetterTex, kLetterTexW, kLetterTexH, GPU_RGBA8)) {
        linearFree(gLetterStaging);
        gLetterStaging = nullptr;
    }
    if (gLetterStaging) {
        std::memset(gLetterStaging, 0, kLetterTexW * kLetterTexH * 4);
        C3D_TexSetFilter(&gLetterTex, GPU_NEAREST, GPU_NEAREST);
        n3dsLettersStart(gSmallLetters);
    }
    C3D_TexSetFilter(&gTex, GPU_LINEAR, GPU_LINEAR);
    return &gTextureHandle;
}
void SDL_DestroyTexture(SDL_Texture*) {
    C3D_TexDelete(&gTex);
    C3D_TexDelete(&gMenuTex);
    if (gLetterStaging) {
        C3D_TexDelete(&gLetterTex);
        linearFree(gLetterStaging);
        gLetterStaging = nullptr;
    }
    linearFree(gStaging);
    linearFree(gMenuStaging);
    gStaging = nullptr;
}
} // extern "C"
int gRowsFirst = 0, gRowsEnd = kFrameH;
void n3dsFrameRows(int first, int end) { gRowsFirst = first; gRowsEnd = end; }
extern "C" {
int SDL_UpdateTexture(SDL_Texture*, const SDL_Rect*, const void* pixels, int pitch) {
    u32 changed = 0;
    static bool first = true;
    const int firstRow = first ? 0 : gRowsFirst, endRow = first ? kFrameH : gRowsEnd;
    gRowsFirst = 0;
    gRowsEnd = kFrameH;
    if (firstRow >= endRow) return 0;
    paintLetters(pixels, firstRow, endRow);
    for (int y = firstRow; y < endRow; ++y) {
        const auto* from = reinterpret_cast<const u32*>(
            static_cast<const u8*>(pixels) + y * pitch);
        u32* to = gStaging + y * kTexW;
        for (int x = 0; x < kFrameW; ++x) {
            const u32 value = __builtin_bswap32(from[x]);
            changed |= to[x] ^ value;
            to[x] = value;
        }
    }
    if (!changed && !first) return 0;
    first = false;
    GSPGPU_FlushDataCache(gStaging + firstRow * kTexW, kTexW * (endRow - firstRow) * 4);
    C3D_SyncDisplayTransfer(
        gStaging, GX_BUFFER_DIM(kTexW, kTexH), static_cast<u32*>(gTex.data),
        GX_BUFFER_DIM(kTexW, kTexH),
        GX_TRANSFER_FLIP_VERT(0) | GX_TRANSFER_OUT_TILED(1) | GX_TRANSFER_RAW_COPY(0) |
            GX_TRANSFER_IN_FORMAT(GX_TRANSFER_FMT_RGBA8) |
            GX_TRANSFER_OUT_FORMAT(GX_TRANSFER_FMT_RGBA8) |
            GX_TRANSFER_SCALING(GX_TRANSFER_SCALE_NO));
    return 0;
}
int SDL_RenderSetLogicalSize(SDL_Renderer*, int, int) { return 0; }
int SDL_SetRenderDrawColor(SDL_Renderer*, Uint8, Uint8, Uint8, Uint8) { return 0; }
int SDL_RenderClear(SDL_Renderer*) { return 0; }
int SDL_RenderCopy(SDL_Renderer*, SDL_Texture*, const SDL_Rect*, const SDL_Rect*) { return 0; }
void SDL_RenderPresent(SDL_Renderer*) {
    const u32 black = C2D_Color32(0, 0, 0, 255);
    if (gSwitchSharp) {
        gSwitchSharp = false;
        gSharp = !gSharp;
        C3D_FrameSync();
        C3D_RenderTargetDelete(gTop);
        gfxSetWide(gSharp);
        gTop = C2D_CreateScreenTarget(GFX_TOP, GFX_LEFT);
    }
    uploadMenu();
    C3D_FrameBegin(C3D_FRAME_SYNCDRAW);
    C2D_TargetClear(gTop, black);
    C2D_SceneBegin(gTop);
    if (gZoom) {
        // 1:1 in height, and two dots wide on the 800-dot screen: sharp text.
        // citro2d measures the wide screen in 400 units.
        const float x = std::clamp(float(int(gPointerX) - 200), 0.0F, 240.0F);
        const float y = std::clamp(float(int(gPointerY) - 120), float(kPictureY),
                                   float(kPictureY + kPictureH - 240));
        drawPart(x, y, 400, 240, 0, 0, 400, 240);
    } else {
        drawWhole(8, 0, 384, 240);
        if (gSharp && gLetterStaging && n3dsLettersAny()) drawLetters();
    }
    if (gBannerShown) {
        constexpr Tex3DS_SubTexture sub{
            kBannerW, kBannerH, 320.0F / kMenuTexW, 1.0F,
            float(320 + kBannerW) / kMenuTexW, 1.0F - float(kBannerH) / kMenuTexH};
        C2D_DrawImageAt(C2D_Image{&gMenuTex, &sub}, (400 - kBannerW) / 2, 6, 0.0F, nullptr, 1.0F, 1.0F);
    }
    C2D_TargetClear(gBottom, black);
    C2D_SceneBegin(gBottom);
    if (n3dsMenuVisible()) {
        drawMenu(0, 0, 320, 240);
    } else {
        if (int x, y, w, h; n3dsScene(x, y, w, h)) {
            // A lesson or a job: in the small picture the text would lie over it. Its
            // window is as wide as this screen, so it is shown alone, dot for dot.
            const float high = h * 320.0F / w, top = 20; // even six lines fit below
            C2D_DrawRectSolid(0, 0, 0, 320, 240, C2D_Color32(0x1a, 0x0a, 0x10, 255));
            C2D_DrawRectSolid(0, top - 2, 0, 320, high + 4, C2D_Color32(0xf0, 0xc8, 0x50, 255));
            drawPart(x, y, w, h, 0, top, 320, high);
        } else {
            drawPart(0, 0, kFrameW, kFrameH, 0, 0, 320, 240);
        }
        const int top = n3dsMenuCovers(160, 230) ? std::min(n3dsOverlayTop(), 220) : n3dsOverlayTop();
        if (top < 240) drawMenu(0, float(top), 320, float(240 - top));
    }
    C3D_FrameEnd(0);
    countPresent();
    gPumped = false;
}

int SDL_PollEvent(SDL_Event* ev) {
    if (!gPumped) {
        gPumped = true;
        pump();
    }
    if (gEvents.empty()) return 0;
    *ev = gEvents.front();
    gEvents.pop_front();
    return 1;
}
// The present call already waits for the screen.
void SDL_Delay(Uint32) { svcSleepThread(100000); }

int SDL_NumJoysticks(void) { return 0; }
int SDL_IsGameController(int) { return 0; }
SDL_GameController* SDL_GameControllerOpen(int) { return nullptr; }
void SDL_GameControllerClose(SDL_GameController*) {}

SDL_AudioDeviceID SDL_OpenAudioDevice(const char*, int, const SDL_AudioSpec* want,
                                      SDL_AudioSpec* got, int) {
    if (R_FAILED(ndspInit())) {
        fail("no sound: sdmc:/3ds/dspfirm.cdc is missing (dump it with DSP1)");
        return 0;
    }
    gWaveMemory = static_cast<u8*>(linearAlloc(kBuffers * kBufferBytes));
    if (!gWaveMemory) {
        ndspExit();
        fail("no memory for sound");
        return 0;
    }
    *got = *want;
    got->freq = 32728; // the DSP's own rate: no resampling, less to synthesize
    got->samples = 512;
    for (int i = 0; i < kBuffers; ++i) {
        gWave[i] = {};
        gWave[i].data_vaddr = gWaveMemory + i * kBufferBytes;
        gWave[i].status = NDSP_WBUF_DONE;
    }
    ndspSetOutputMode(NDSP_OUTPUT_STEREO);
    ndspChnReset(0);
    ndspChnSetInterp(0, NDSP_INTERP_NONE);
    ndspChnSetRate(0, static_cast<float>(got->freq));
    ndspChnSetFormat(0, NDSP_FORMAT_STEREO_PCM16);
    float mix[12]{1.0F, 1.0F};
    ndspChnSetMix(0, mix);
    gAudioUp = true;
    makeChime();
    return 1;
}
void SDL_CloseAudioDevice(SDL_AudioDeviceID) {
    if (!gAudioUp) return;
    n3dsVoiceClose();
    ndspChnWaveBufClear(0);
    ndspChnWaveBufClear(1);
    ndspExit();
    if (gChimeSound) linearFree(gChimeSound);
    gChimeSound = nullptr;
    linearFree(gWaveMemory);
    gAudioUp = false;
}
void SDL_PauseAudioDevice(SDL_AudioDeviceID, int pause) {
    if (gAudioUp) ndspChnSetPaused(0, pause != 0);
}
int SDL_QueueAudio(SDL_AudioDeviceID, const void* data, Uint32 size) {
    if (size > kBufferBytes) return fail("sound block too large");
    for (auto& wave : gWave) {
        if (wave.status != NDSP_WBUF_DONE && wave.status != NDSP_WBUF_FREE) continue;
        std::memcpy(const_cast<void*>(static_cast<const void*>(wave.data_vaddr)), data, size);
        DSP_FlushDataCache(wave.data_vaddr, size);
        wave.nsamples = size / 4U;
        ndspChnWaveBufAdd(0, &wave);
        return 0;
    }
    return fail("sound queue full");
}
Uint32 SDL_GetQueuedAudioSize(SDL_AudioDeviceID) {
    Uint32 total = 0;
    for (const auto& wave : gWave)
        if (wave.status == NDSP_WBUF_QUEUED || wave.status == NDSP_WBUF_PLAYING)
            total += wave.nsamples * 4U;
    return total;
}
void SDL_ClearQueuedAudio(SDL_AudioDeviceID) {
    ndspChnWaveBufClear(0);
    for (auto& wave : gWave) wave.status = NDSP_WBUF_DONE;
}
}

bool n3dsSoundUp() { return gAudioUp; }
// Sound synthesis runs on the New 3DS's extra core so that it neither slows
// the game nor stutters with it; older models fall back to sharing a core.
void* n3dsStartAudioThread(void (*entry)(void*), void* argument) {
    for (const int core : {2, -2})
        if (Thread thread = threadCreate(entry, argument, 256 * 1024, 0x2F, core, false))
            return thread;
    return nullptr;
}
void n3dsJoinAudioThread(void* handle) {
    const auto thread = static_cast<Thread>(handle);
    threadJoin(thread, U64_MAX);
    threadFree(thread);
}
