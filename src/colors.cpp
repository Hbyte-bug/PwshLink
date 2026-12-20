#include "colors.h"
#include "util.h"
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cctype>

ColorScheme preset1() {
    ColorScheme c;
    c.command = {59, 130, 246};
    c.argument = {255, 165, 0};
    c.stringContent = {255, 165, 0};
    c.quote = {255, 120, 180};
    c.flag = {192, 132, 252};
    c.variable = {34, 211, 238};
    c.op = {255, 209, 102};
    c.comment = {138, 143, 152};
    c.number = {248, 113, 113};
    c.input = {248, 250, 252};
    c.promptPs = {0, 255, 255};
    c.promptPath = {255, 255, 0};
    c.promptSymbol = {255, 255, 255};
    c.suggestion = {107, 114, 128};
    c.preset = 0;
    return c;
}

std::wstring defaultColorSchemePath() {
    std::wstring env = getEnv(L"PWSHCLINK_COLORS");
    if (!env.empty()) return env;
    return appDataDir() + L"\\PwshClink\\colors.ini";
}

static int hexVal(wchar_t c) {
    if (c >= L'0' && c <= L'9') return c - L'0';
    if (c >= L'a' && c <= L'f') return c - L'a' + 10;
    if (c >= L'A' && c <= L'F') return c - L'A' + 10;
    return -1;
}

static bool parseColor(const std::wstring& value, Color& out) {
    std::wstring s = trim(value);
    if (!s.empty() && s[0] == L'#') s.erase(0, 1);
    if (s.size() != 6) return false;
    int v[6];
    for (int i = 0; i < 6; ++i) {
        v[i] = hexVal(s[i]);
        if (v[i] < 0) return false;
    }
    out.r = v[0] * 16 + v[1];
    out.g = v[2] * 16 + v[3];
    out.b = v[4] * 16 + v[5];
    return true;
}

std::wstring ansiColor(const Color& c) {
    return L"\x1b[38;2;" + std::to_wstring(c.r) + L";" + std::to_wstring(c.g) + L";" + std::to_wstring(c.b) + L"m";
}

static std::wstring formatColor(const Color& c) {
    wchar_t buf[8];
    swprintf(buf, 8, L"#%02X%02X%02X", c.r, c.g, c.b);
    return buf;
}

bool loadColorScheme(const std::wstring& path, ColorScheme& out) {
    out = preset1();
    std::ifstream in(path.c_str(), std::ios::binary);
    if (!in) return false;
    std::string raw;
    while (std::getline(in, raw)) {
        if (!raw.empty() && raw.back() == '\r') raw.pop_back();
        std::wstring line = trim(utf8ToWide(raw));
        if (line.empty() || line[0] == L'#' || line[0] == L';' || line[0] == L'[') continue;
        size_t eq = line.find(L'=');
        if (eq == std::wstring::npos) continue;
        std::wstring key = trim(line.substr(0, eq));
        std::wstring value = trim(line.substr(eq + 1));
        if (key == L"preset") {
            out.preset = (value == L"custom" || value == L"1") ? 1 : 0;
        } else if (key == L"command") parseColor(value, out.command);
        else if (key == L"argument") parseColor(value, out.argument);
        else if (key == L"string") parseColor(value, out.stringContent);
        else if (key == L"quote") parseColor(value, out.quote);
        else if (key == L"flag") parseColor(value, out.flag);
        else if (key == L"variable") parseColor(value, out.variable);
        else if (key == L"operator") parseColor(value, out.op);
        else if (key == L"comment") parseColor(value, out.comment);
        else if (key == L"number") parseColor(value, out.number);
        else if (key == L"input") parseColor(value, out.input);
        else if (key == L"prompt_ps") parseColor(value, out.promptPs);
        else if (key == L"prompt_path") parseColor(value, out.promptPath);
        else if (key == L"prompt_symbol") parseColor(value, out.promptSymbol);
        else if (key == L"suggestion") parseColor(value, out.suggestion);
    }
    if (out.preset == 0) out = preset1();
    return true;
}

bool saveColorScheme(const std::wstring& path, const ColorScheme& s) {
    ensureParentDir(path);
    std::ofstream out(path.c_str(), std::ios::binary | std::ios::trunc);
    if (!out) return false;
    out << "; PwshClink color scheme\r\n";
    out << "[colors]\r\n";
    out << "preset=" << (s.preset == 1 ? "custom" : "preset1") << "\r\n";
    out << "command=" << wideToUtf8(formatColor(s.command)) << "\r\n";
    out << "argument=" << wideToUtf8(formatColor(s.argument)) << "\r\n";
    out << "string=" << wideToUtf8(formatColor(s.stringContent)) << "\r\n";
    out << "quote=" << wideToUtf8(formatColor(s.quote)) << "\r\n";
    out << "flag=" << wideToUtf8(formatColor(s.flag)) << "\r\n";
    out << "variable=" << wideToUtf8(formatColor(s.variable)) << "\r\n";
    out << "operator=" << wideToUtf8(formatColor(s.op)) << "\r\n";
    out << "comment=" << wideToUtf8(formatColor(s.comment)) << "\r\n";
    out << "number=" << wideToUtf8(formatColor(s.number)) << "\r\n";
    out << "input=" << wideToUtf8(formatColor(s.input)) << "\r\n";
    out << "prompt_ps=" << wideToUtf8(formatColor(s.promptPs)) << "\r\n";
    out << "prompt_path=" << wideToUtf8(formatColor(s.promptPath)) << "\r\n";
    out << "prompt_symbol=" << wideToUtf8(formatColor(s.promptSymbol)) << "\r\n";
    out << "suggestion=" << wideToUtf8(formatColor(s.suggestion)) << "\r\n";
    return static_cast<bool>(out);
}
