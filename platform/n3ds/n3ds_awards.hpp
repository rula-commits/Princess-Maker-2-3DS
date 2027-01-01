#pragma once
// Achievements. They only read the game's own counters; nothing in the game
// or in its save files is changed. Progress is shared by all saves.
#include <cstdint>
#include <functional>
#include <set>
#include <string>
#include <vector>

struct N3dsAward {
    const char* id;
    int group;
    const char* name;
    const char* goal;
    const char* rule;
};
int n3dsAwardCount();
const N3dsAward& n3dsAward(int index);
int n3dsAwardGroups();
const char* n3dsAwardGroupName(int group);

class N3dsAwardTracker {
public:
    using Reader = std::function<int(const std::string&)>; // a game variable's value
    // file: where earned ids are kept, one per line. Empty: memory only.
    void open(std::string file);
    // Call often. Returns the awards earned since the last call.
    std::vector<int> update(const std::string& program, const Reader& value);
    bool earned(int index) const;
    int earnedCount(int group = -1) const;
    void sessionEnded(); // back to the title, or a different game was loaded

private:
    void finishScript();
    void give(int index);
    bool holds(const char* rule, const Reader& value) const;
    std::string file_, program_;
    std::set<std::string> ids_;
    std::vector<int> fresh_;
    int sinceCheck_{};
    bool playing_{};
    int workDays_{}, successDays_{};
    bool winning_{};
};
