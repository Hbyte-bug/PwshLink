#pragma once
#include <string>
#include <vector>

struct CompletionResult {
    size_t start = 0;
    size_t end = 0;
    std::wstring token;
    std::vector<std::wstring> candidates;
};

CompletionResult completeToken(const std::wstring& line, size_t cursor,
                               const std::vector<std::wstring>& commands,
                               const std::wstring& cwd);
std::wstring longestCommonPrefix(const std::vector<std::wstring>& values);
