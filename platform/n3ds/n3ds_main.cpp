// 3DS start-up: checks the SD card, explains what is missing, keeps a log,
// then runs the unchanged desktop main loop.
#include <3ds.h>

#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <exception>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

#include "n3ds_menu.hpp"
#include "n3ds_voice.hpp"
#include "pm2/sha256.hpp"

int pm2x_main(int argc, char** argv);
int n3dsSelfTest(const std::string& fontPath);

extern "C" {
u32 __stacksize__ = 1024 * 1024;
u32 __ctru_linear_heap_size = 12 * 1024 * 1024;
extern u32 __ctru_heap, __ctru_linear_heap, __ctru_heap_size;
extern char *fake_heap_start, *fake_heap_end;

// Replaces libctru's own version (zlib licence), which in libctru releases up to
// at least the one in devkitPro on 2027-01-01 asks for all that is left as one
// heap. With the 178 MB of a .cia that is more than the heap's address range
// holds, and the program stopped before its first line.
void __system_allocateHeaps(void) {
    constexpr u32 kMost = 0x0E000000 - 0x08000000;
    Handle limit = 0;
    s64 total = 0, used = 0;
    ResourceLimitType type = RESLIMIT_COMMIT;
    if (R_FAILED(svcGetResourceLimit(&limit, CUR_PROCESS_HANDLE))) svcBreak(USERBREAK_PANIC);
    svcGetResourceLimitLimitValues(&total, limit, &type, 1);
    svcGetResourceLimitCurrentValues(&used, limit, &type, 1);
    svcCloseHandle(limit);
    const u32 left = static_cast<u32>(total - used) & ~0xFFFu;
    if (left <= __ctru_linear_heap_size) svcBreak(USERBREAK_PANIC);
    __ctru_heap_size = left - __ctru_linear_heap_size;
    if (__ctru_heap_size > kMost) __ctru_heap_size = kMost;
    const MemPerm rw = static_cast<MemPerm>(MEMPERM_READ | MEMPERM_WRITE);
    if (R_FAILED(svcControlMemory(&__ctru_heap, 0x08000000, 0, __ctru_heap_size, MEMOP_ALLOC, rw)) ||
        R_FAILED(svcControlMemory(&__ctru_linear_heap, 0, 0, __ctru_linear_heap_size, MEMOP_ALLOC_LINEAR, rw)))
        svcBreak(USERBREAK_PANIC);
    mappableInit(OS_MAP_AREA_BEGIN, OS_MAP_AREA_END);
    fake_heap_start = reinterpret_cast<char*>(__ctru_heap);
    fake_heap_end = fake_heap_start + __ctru_heap_size;
}
}

namespace {
constexpr char kRoot[] = "/3ds/pm2x";
constexpr char kGame[] = "/3ds/pm2x/game";
constexpr char kLog[] = "/3ds/pm2x/log.txt";

std::string findFile(const char* name) {
    std::string found;
    if (DIR* dir = opendir(kGame)) {
        while (const dirent* entry = readdir(dir))
            if (strcasecmp(entry->d_name, name) == 0) found = entry->d_name;
        closedir(dir);
    }
    return found.empty() ? found : std::string(kGame) + "/" + found;
}

void showConsole() {
    gfxFlushBuffers();
    gfxSwapBuffers();
    gspWaitForVBlank();
}

// True when the self-test was asked for.
bool waitForStart() {
    std::printf("\nSTART: leave   X: self-test\n");
    while (aptMainLoop()) {
        hidScanInput();
        if (hidKeysDown() & KEY_START) break;
        if (hidKeysDown() & KEY_X) return true;
        showConsole();
    }
    return false;
}

void openLog() {
    static bool open = false;
    if (open) return;
    open = true;
    std::freopen(kLog, "w", stderr);
    std::setvbuf(stderr, nullptr, _IOLBF, 1024);
}

bool filesReady() {
    bool ok = true;
    for (const char* name : {"LIBINDEX.DIR", "TXRT.LBX", "NAMEFILE.EMS", "FONT.BMP"}) {
        const bool present = !findFile(name).empty();
        std::printf("  %-13s %s\n", name, present ? "found" : "MISSING");
        ok = ok && present;
    }
    if (!ok) {
        std::printf("\nCopy your PC-98 Princess Maker 2\nfiles and FONT.BMP to\n  sdmc:%s/\n", kGame);
        return false;
    }
    struct Known { const char* name; const char* hash; };
    for (const auto& known : {
             Known{"LIBINDEX.DIR", "99168de3727bf3b546384a84d28df8c3c87f506e368bc740fa7c9fd1763e32e8"},
             Known{"TXRT.LBX", "a8af38bf86237ed1c33ac93e5257d8afe92644421493b9f37597ab982daee918"}}) {
        if (pm2::sha256File(findFile(known.name)) != known.hash) {
            std::printf("\n%s is from another version, or\nwas patched. Only the original\n"
                        "Japanese PC-98 version works.\n", known.name);
            ok = false;
        }
    }
    return ok;
}

void showLogTail() {
    std::printf("\nThe game stopped. Last messages:\n\n");
    std::vector<std::string> lines;
    if (FILE* file = std::fopen(kLog, "r")) {
        char line[256];
        while (std::fgets(line, sizeof line, file)) lines.emplace_back(line);
        std::fclose(file);
    }
    for (std::size_t i = lines.size() > 8 ? lines.size() - 8 : 0; i < lines.size(); ++i)
        std::printf("%s", lines[i].c_str());
    std::printf("\nFull log: sdmc:%s\n", kLog);
}
} // namespace

#include "n3ds_files.hpp"
void n3dsLogSpeed();
int main(int, char**) {
    osSetSpeedupEnable(true);
    gfxInitDefault();
    consoleInit(GFX_TOP, nullptr);
    std::printf("PM2X for New Nintendo 3DS\n\n");
    mkdir("/3ds", 0777);
    mkdir(kRoot, 0777);
    mkdir(kGame, 0777);
    chdir(kRoot);
    openLog();
    std::fprintf(stderr, "PM2X 3DS test 20: started\n");

    bool isNew = false;
    APT_CheckNew3DS(&isNew);
    if (!isNew) std::printf("This is not a New 3DS. It may be very\nslow or run out of memory.\n\n");

    n3dsAwardsOpen(std::string(kRoot) + "/awards.txt");
    n3dsVoiceOpen(kRoot);
    n3dsStoryNotesOpen(std::string(kRoot) + "/story.txt");
    showConsole();
    int result = 1;
    const bool ready = filesReady();
    std::fprintf(stderr, "game files: %s\n", ready ? "ready" : "not ready");
    if (ready) {
        std::printf("\nStarting...\n");
        showConsole();
        openLog();
        char program[] = "/3ds/pm2x/pm2x", folder[] = "/3ds/pm2x/game";
        char* args[] = {program, folder, nullptr};
        try {
            result = pm2x_main(2, args);
        } catch (const std::exception& ex) {
            std::fprintf(stderr, "stopped: %s\n", ex.what());
            result = 1;
        }
        n3dsStoryNotesSave();
        n3dsFilesFinish();
        n3dsLogSpeed();
        std::fflush(stderr);
        if (result != 0) {
            std::fflush(stderr);
            gfxExit();
            gfxInitDefault();
            consoleInit(GFX_TOP, nullptr);
            showLogTail();
        }
    }
    if (result != 0 && waitForStart()) {
        openLog();
        n3dsSelfTest(findFile("FONT.BMP"));
        std::fflush(stderr);
    }
    gfxExit();
    return 0;
}
