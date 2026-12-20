#pragma once
#include <string>
#include <vector>

class History {
public:
    History(std::wstring path, size_t maxEntries = 5000);
    bool load();
    void save() const;
    void add(const std::wstring& command);
    void clear();
    const std::vector<std::wstring>& entries() const { return entries_; }
    std::wstring path() const { return path_; }
private:
    std::vector<std::wstring> entries_;
    std::wstring path_;
    size_t maxEntries_;
};
