#include "n3ds_awards.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "awards.inc"
#include "n3ds_files.hpp"

namespace {
bool starts(const std::string& text, const char* prefix) {
    return text.compare(0, std::strlen(prefix), prefix) == 0;
}
const char* contestOf(const std::string& program) {
    if (starts(program, "SSBFIN")) return "win BATTLE";
    if (starts(program, "SSARTS")) return "win ART";
    if (starts(program, "SSDANC")) return "win DANCE";
    if (starts(program, "SSCOOK")) return "win COOK";
    return nullptr;
}
int numberIn(const std::string& program, std::size_t from) {
    return program.size() > from ? std::atoi(program.c_str() + from) : 0;
}
} // namespace

int n3dsAwardCount() { return static_cast<int>(sizeof kAwards / sizeof kAwards[0]); }
const N3dsAward& n3dsAward(int index) { return kAwards[index]; }
int n3dsAwardGroups() { return static_cast<int>(sizeof kGroups / sizeof kGroups[0]); }
const char* n3dsAwardGroupName(int group) { return kGroups[group]; }

void N3dsAwardTracker::open(std::string file) {
    file_ = std::move(file);
    ids_.clear();
    if (FILE* in = file_.empty() ? nullptr : std::fopen(file_.c_str(), "r")) {
        char line[64];
        while (std::fgets(line, sizeof line, in)) {
            line[std::strcspn(line, "\r\n")] = 0;
            if (*line) ids_.insert(line);
        }
        std::fclose(in);
    }
}
bool N3dsAwardTracker::earned(int index) const { return ids_.count(kAwards[index].id) != 0; }
int N3dsAwardTracker::earnedCount(int group) const {
    int count = 0;
    for (int i = 0; i < n3dsAwardCount(); ++i)
        if ((group < 0 || kAwards[i].group == group) && earned(i)) ++count;
    return count;
}
void N3dsAwardTracker::give(int index) {
    if (!ids_.insert(kAwards[index].id).second) return;
    fresh_.push_back(index);
    // Adding a line keeps every earlier one safe if the power goes.
    if (!file_.empty()) n3dsAppend(file_, std::string(kAwards[index].id) + "\n");
}
bool N3dsAwardTracker::holds(const char* rule, const Reader& value) const {
    // NAME>=N, or several joined with &.
    while (*rule) {
        const char* at = std::strstr(rule, ">=");
        if (!at) return false;
        if (value(std::string(rule, at)) < std::atoi(at + 2)) return false;
        const char* next = std::strchr(at, '&');
        if (!next) return true;
        rule = next + 1;
    }
    return false;
}
// Results are given when their script ends, so a banner never spoils them.
void N3dsAwardTracker::finishScript() {
    char rule[32] = "";
    if (starts(program_, "JOB") && workDays_ > 0 && successDays_ == workDays_)
        std::snprintf(rule, sizeof rule, "perfect %d", numberIn(program_, 3));
    else if (contestOf(program_) && winning_)
        std::snprintf(rule, sizeof rule, "%s", contestOf(program_));
    else if (starts(program_, "EEWK"))
        std::snprintf(rule, sizeof rule, "career %d", numberIn(program_, 4));
    else if (starts(program_, "EEWE") && !starts(program_, "EEWEDD"))
        std::snprintf(rule, sizeof rule, "wedding %d", numberIn(program_, 4));
    for (int i = 0; *rule && i < n3dsAwardCount(); ++i)
        if (std::strcmp(kAwards[i].rule, rule) == 0 ||
            (starts(rule, "career") && std::strcmp(kAwards[i].rule, "career 0") == 0)) give(i);
    workDays_ = successDays_ = 0;
    winning_ = false;
}
void N3dsAwardTracker::sessionEnded() {
    program_.clear();
    playing_ = false;
    workDays_ = successDays_ = 0;
    winning_ = false;
}
std::vector<int> N3dsAwardTracker::update(const std::string& program, const Reader& value) {
    // Reading every counter takes a while: once on arrival, then now and then.
    bool check = ++sinceCheck_ >= 120;
    if (program != program_) {
        check = true;
        if (playing_) finishScript();
        program_ = program;
        // Counters are only meaningful once a game is really under way.
        if (starts(program, "START") || starts(program, "PARAINIT") || program.empty())
            playing_ = false;
        else if (starts(program, "MAINLOOP"))
            playing_ = true;
    }
    if (playing_) {
        if (starts(program, "JOB")) {
            const int work = value("WORK_DAYS");
            if (work < workDays_) finishScript(); // the same job again, straight after
            workDays_ = work;
            successDays_ = value("SUCCESS_DAYS");
        } else if (starts(program, "SSBFIN")) {
            winning_ = value("CMN_VICTORY1") == 1;
        } else if (starts(program, "SSARTS") || starts(program, "SSCOOK")) {
            winning_ = value("ENTRY_YUSHO") == 1;
        } else if (starts(program, "SSDANC")) {
            winning_ = value("SEQ_PLAYER[" + std::to_string(value("SHO_ENTRY_TOTAL")) + "]") == 1;
        }
        // The main menu is a calm moment; an ending never returns to it.
        if (check && (starts(program, "MAINLOOP") || starts(program, "EEWK"))) {
            sinceCheck_ = 0;
            for (int i = 0; i < n3dsAwardCount(); ++i)
                if (std::strstr(kAwards[i].rule, ">=") && !earned(i) && holds(kAwards[i].rule, value))
                    give(i);
        }
    }
    auto result = std::move(fresh_);
    fresh_.clear();
    return result;
}
