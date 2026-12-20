#include "history.h"
#include "util.h"
#include <fstream>
#include <algorithm>

History::History(std::wstring path, size_t maxEntries)
    : path_(std::move(path)), maxEntries_(maxEntries ? maxEntries : 5000) {}

bool History::load() {
    entries_.clear();
    std::ifstream in(path_.c_str(), std::ios::binary);
    if (!in) return false;
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        std::wstring cmd = unescapeHistory(utf8ToWide(line));
        if (!cmd.empty()) entries_.push_back(std::move(cmd));
    }
    if (entries_.size() > maxEntries_) {
        entries_.erase(entries_.begin(), entries_.end() - (ptrdiff_t)maxEntries_);
    }
    return true;
}

void History::save() const {
    ensureParentDir(path_);
    std::ofstream out(path_.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) return;
    size_t start = entries_.size() > maxEntries_ ? entries_.size() - maxEntries_ : 0;
    for (size_t i = start; i < entries_.size(); ++i) {
        out << wideToUtf8(escapeHistory(entries_[i])) << "\n";
    }
}

void History::add(const std::wstring& command) {
    if (command.empty()) return;
    entries_.erase(std::remove(entries_.begin(), entries_.end(), command), entries_.end());
    entries_.push_back(command);
    if (entries_.size() > maxEntries_) {
        entries_.erase(entries_.begin(), entries_.end() - (ptrdiff_t)maxEntries_);
    }
    save();
}

void History::clear() {
    entries_.clear();
    save();
}

