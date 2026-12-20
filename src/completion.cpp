#include "completion.h"
#include "util.h"
#include <algorithm>
#include <cwctype>
#include <windows.h>

static bool isDelimiter(wchar_t c) {
    return c == L'|' || c == L'&' || c == L';' || c == L'(' || c == L')' || c == L'{' || c == L'}';
}

static bool isPathToken(const std::wstring& token) {
    return token.find(L'\\') != std::wstring::npos || token.find(L'/') != std::wstring::npos ||
           token.rfind(L".", 0) == 0 || token.rfind(L"~", 0) == 0;
}

static bool isAbsolutePath(const std::wstring& p) {
    if (p.size() >= 2 && p[1] == L':') return true;
    if (p.size() >= 2 && p[0] == L'\\' && p[1] == L'\\') return true;
    return !p.empty() && (p[0] == L'\\' || p[0] == L'/');
}

static std::vector<std::wstring> completePaths(const std::wstring& token, const std::wstring& cwd0) {
    std::wstring cwd = cwd0;
    if (cwd.empty()) { wchar_t b[MAX_PATH * 4]; DWORD n = GetCurrentDirectoryW((DWORD)(sizeof(b) / sizeof(b[0])), b); if (n) cwd.assign(b, n); }
    std::wstring t = token;
    if (t.size() >= 2 && t.front() == L'"' && t.back() == L'"') t = t.substr(1, t.size() - 2);
    size_t sep = t.find_last_of(L"\\/");
    std::wstring dirPart = sep == std::wstring::npos ? L"" : t.substr(0, sep + 1);
    std::wstring base = sep == std::wstring::npos ? t : t.substr(sep + 1);
    std::wstring dir = dirPart;
    if (dir.empty()) dir = cwd + L"\\";
    else if (!isAbsolutePath(dir)) dir = cwd + L"\\" + dir;
    std::wstring pattern = dir + L"*";
    WIN32_FIND_DATAW fd{};
    HANDLE h = FindFirstFileW(pattern.c_str(), &fd);
    std::vector<std::wstring> out;
    if (h == INVALID_HANDLE_VALUE) return out;
    do {
        std::wstring name = fd.cFileName;
        if (name == L"." || name == L"..") continue;
        if (!startsWithCI(name, base)) continue;
        bool isDir = (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        std::wstring candidate = dirPart + name + (isDir ? L"\\" : L"");
        if (candidate.find(L' ') != std::wstring::npos && (token.empty() || token[0] != L'"')) candidate = L"\"" + candidate + L"\"";
        out.push_back(candidate);
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    std::sort(out.begin(), out.end(), [](const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
    return out;
}

CompletionResult completeToken(const std::wstring& line, size_t cursor,
                               const std::vector<std::wstring>& commands,
                               const std::wstring& cwd) {
    CompletionResult r;
    if (cursor > line.size()) cursor = line.size();
    size_t start = cursor;
    while (start > 0 && !iswspace(line[start - 1]) && !isDelimiter(line[start - 1])) --start;
    r.start = start;
    r.end = cursor;
    r.token = line.substr(start, cursor - start);
    size_t p = start;
    while (p > 0 && iswspace(line[p - 1])) --p;
    bool commandPosition = p == 0 || isDelimiter(line[p - 1]);
    if (r.token.empty()) return r;
    if (!commandPosition && r.token[0] == L'-') return r;

    bool pathOnly = !commandPosition || isPathToken(r.token);
    if (pathOnly) {
        r.candidates = completePaths(r.token, cwd);
    } else {
        for (const auto& cmd : commands) {
            if (startsWithCI(cmd, r.token)) r.candidates.push_back(cmd);
        }
        std::sort(r.candidates.begin(), r.candidates.end(), [](const std::wstring& a, const std::wstring& b) { return _wcsicmp(a.c_str(), b.c_str()) < 0; });
    }
    return r;
}

std::wstring longestCommonPrefix(const std::vector<std::wstring>& values) {
    if (values.empty()) return L"";
    std::wstring p = values[0];
    for (size_t i = 1; i < values.size(); ++i) {
        size_t n = (std::min)(p.size(), values[i].size());
        size_t k = 0;
        while (k < n && p[k] == values[i][k]) ++k;
        p.resize(k);
    }
    return p;
}

