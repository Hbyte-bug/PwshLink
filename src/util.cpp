#include "util.h"
#include <algorithm>
#include <cwctype>
#include <sstream>

std::wstring utf8ToWide(const std::string& s) {
    if (s.empty()) return L"";
    int n = MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0);
    if (n <= 0) return L"";
    std::wstring out((size_t)n, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n);
    return out;
}

std::string wideToUtf8(const std::wstring& s) {
    if (s.empty()) return "";
    int n = WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr);
    if (n <= 0) return "";
    std::string out((size_t)n, '\0');
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), out.data(), n, nullptr, nullptr);
    return out;
}

std::wstring toLower(std::wstring s) {
    for (auto& c : s) c = (wchar_t)towlower(c);
    return s;
}

std::wstring trim(const std::wstring& s) {
    size_t a = 0, b = s.size();
    while (a < b && iswspace(s[a])) ++a;
    while (b > a && iswspace(s[b - 1])) --b;
    return s.substr(a, b - a);
}

bool startsWithCI(const std::wstring& s, const std::wstring& prefix) {
    if (prefix.size() > s.size()) return false;
    return _wcsnicmp(s.c_str(), prefix.c_str(), prefix.size()) == 0;
}

std::wstring getEnv(const wchar_t* name, const std::wstring& def) {
    DWORD n = GetEnvironmentVariableW(name, nullptr, 0);
    if (!n) return def;
    std::wstring out(n, L'\0');
    DWORD got = GetEnvironmentVariableW(name, out.data(), n);
    if (!got) return def;
    out.resize(got);
    return out;
}

std::wstring exeDir() {
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetModuleFileNameW(nullptr, buf, (DWORD)(sizeof(buf) / sizeof(buf[0])));
    std::wstring p(buf, n);
    size_t pos = p.find_last_of(L"\\/");
    return pos == std::wstring::npos ? L"." : p.substr(0, pos);
}

std::wstring appDataDir() {
    std::wstring p = getEnv(L"APPDATA");
    if (p.empty()) p = getEnv(L"USERPROFILE") + L"\\AppData\\Roaming";
    return p;
}

std::wstring ensureParentDir(const std::wstring& file) {
    size_t pos = file.find_last_of(L"\\/");
    if (pos == std::wstring::npos) return file;
    std::wstring dir = file.substr(0, pos);
    std::wstring cur;
    for (size_t i = 0; i < dir.size(); ++i) {
        wchar_t c = dir[i];
        cur.push_back(c);
        if ((c == L'\\' || c == L'/') && cur.size() > 1 && cur.back() != L':') {
            CreateDirectoryW(cur.c_str(), nullptr);
        }
    }
    CreateDirectoryW(dir.c_str(), nullptr);
    return file;
}

std::wstring quoteArg(const std::wstring& arg) {
    if (arg.empty()) return L"\"\"";
    if (arg.find_first_of(L" \t\"") == std::wstring::npos) return arg;
    std::wstring out = L"\"";
    size_t backslashes = 0;
    for (wchar_t c : arg) {
        if (c == L'\\') {
            ++backslashes;
        } else if (c == L'"') {
            out.append(backslashes * 2 + 1, L'\\');
            out.push_back(L'"');
            backslashes = 0;
        } else {
            out.append(backslashes, L'\\');
            backslashes = 0;
            out.push_back(c);
        }
    }
    out.append(backslashes * 2, L'\\');
    out.push_back(L'"');
    return out;
}

int charWidth(wchar_t c) {
    if (c == 0) return 0;
    if (c < 32 || c == 0x7f) return 0;
    if (c >= 0x0300 && c <= 0x036f) return 0;
    if (c >= 0x1ab0 && c <= 0x1aff) return 0;
    if (c >= 0x20d0 && c <= 0x20ff) return 0;
    if (c >= 0xfe20 && c <= 0xfe2f) return 0;
    if (c >= 0x1100 && c <= 0x115f) return 2;
    if (c >= 0x2e80 && c <= 0xa4cf) return 2;
    if (c >= 0xac00 && c <= 0xd7a3) return 2;
    if (c >= 0xf900 && c <= 0xfaff) return 2;
    if (c >= 0xfe10 && c <= 0xfe19) return 2;
    if (c >= 0xfe30 && c <= 0xfe6f) return 2;
    if (c >= 0xff00 && c <= 0xff60) return 2;
    if (c >= 0xffe0 && c <= 0xffe6) return 2;
    return 1;
}

int displayWidth(const std::wstring& s) {
    int w = 0;
    for (wchar_t c : s) w += charWidth(c);
    return w;
}

std::wstring escapeHistory(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size() + 8);
    for (wchar_t c : s) {
        if (c == L'\\') out += L"\\\\";
        else if (c == L'\n') out += L"\\n";
        else if (c == L'\r') out += L"\\r";
        else out.push_back(c);
    }
    return out;
}

std::wstring unescapeHistory(const std::wstring& s) {
    std::wstring out;
    out.reserve(s.size());
    for (size_t i = 0; i < s.size(); ++i) {
        wchar_t c = s[i];
        if (c == L'\\' && i + 1 < s.size()) {
            wchar_t n = s[++i];
            if (n == L'n') out.push_back(L'\n');
            else if (n == L'r') out.push_back(L'\r');
            else if (n == L'\\') out.push_back(L'\\');
            else { out.push_back(L'\\'); out.push_back(n); }
        } else {
            out.push_back(c);
        }
    }
    return out;
}

std::vector<std::wstring> splitLines(const std::wstring& s) {
    std::vector<std::wstring> lines;
    std::wstring cur;
    for (wchar_t c : s) {
        if (c == L'\n') { lines.push_back(cur); cur.clear(); }
        else if (c != L'\r') cur.push_back(c);
    }
    if (!cur.empty()) lines.push_back(cur);
    return lines;
}

std::wstring formatColumns(const std::vector<std::wstring>& items, int width) {
    if (items.empty()) return L"";
    int maxw = 0;
    for (const auto& it : items) maxw = (std::max)(maxw, displayWidth(it));
    maxw += 2;
    int cols = (std::max)(1, width / (std::max)(1, maxw));
    std::wstring out;
    for (size_t i = 0; i < items.size(); ++i) {
        out += items[i];
        int pad = maxw - displayWidth(items[i]);
        out.append((size_t)pad, L' ');
        if ((i + 1) % (size_t)cols == 0) out += L"\n";
    }
    if (!out.empty() && out.back() != L'\n') out += L"\n";
    return out;
}

std::wstring colorize(const std::wstring& text, WORD) { return text; }

