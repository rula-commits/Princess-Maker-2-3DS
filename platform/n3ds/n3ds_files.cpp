#include "n3ds_files.hpp"

#include <cstdio>
#include <deque>
#include <utility>

#ifdef __3DS__
#include <3ds.h>
#endif

namespace {
void write(const std::string& file, const std::string& text) {
    if (FILE* out = std::fopen(file.c_str(), "ab")) {
        std::fwrite(text.data(), 1, text.size(), out);
        std::fclose(out);
    }
}
#ifdef __3DS__
LightLock gLock;
LightEvent gWork;
std::deque<std::pair<std::string, std::string>> gJobs;
Thread gThread = nullptr;
bool gEnd = false;
void loop(void*) {
    for (;;) {
        LightLock_Lock(&gLock);
        const bool none = gJobs.empty(), end = gEnd;
        std::pair<std::string, std::string> job;
        if (!none) { job = std::move(gJobs.front()); gJobs.pop_front(); }
        LightLock_Unlock(&gLock);
        if (!none) write(job.first, job.second);
        else if (end) return;
        else LightEvent_Wait(&gWork);
    }
}
#endif
} // namespace

void n3dsAppend(const std::string& file, const std::string& text) {
#ifdef __3DS__
    if (!gThread) {
        LightLock_Init(&gLock);
        LightEvent_Init(&gWork, RESET_ONESHOT);
        gEnd = false;
        gThread = threadCreate(loop, nullptr, 16 * 1024, 0x3C, -2, false); // after the game
    }
    if (gThread) {
        LightLock_Lock(&gLock);
        gJobs.emplace_back(file, text);
        LightLock_Unlock(&gLock);
        LightEvent_Signal(&gWork);
        return;
    }
#endif
    write(file, text);
}
void n3dsFilesFinish() {
#ifdef __3DS__
    if (!gThread) return;
    LightLock_Lock(&gLock);
    gEnd = true;
    LightLock_Unlock(&gLock);
    LightEvent_Signal(&gWork);
    threadJoin(gThread, U64_MAX);
    threadFree(gThread);
    gThread = nullptr;
#endif
}
