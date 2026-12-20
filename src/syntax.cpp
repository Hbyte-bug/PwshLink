#include "syntax.h"
#include <algorithm>
#include <cwctype>

static const WORD SYN_INPUT = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
static const WORD SYN_COMMAND = FOREGROUND_BLUE | FOREGROUND_INTENSITY;
static const WORD SYN_ARGUMENT = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
static const WORD SYN_STRING = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
static const WORD SYN_QUOTE = FOREGROUND_RED | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
static const WORD SYN_VARIABLE = FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
static const WORD SYN_FLAG = FOREGROUND_RED | FOREGROUND_BLUE | FOREGROUND_INTENSITY;
static const WORD SYN_OPERATOR = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY;
static const WORD SYN_COMMENT = FOREGROUND_INTENSITY;
static const WORD SYN_NUMBER = FOREGROUND_RED | FOREGROUND_INTENSITY;

static bool isDelimiter(wchar_t c) {
    return c == L'|' || c == L'&' || c == L';' || c == L'(' || c == L')' ||
           c == L'{' || c == L'}' || c == L'>' || c == L'<' || c == L'=' ||
           c == L',' || c == L'+' || c == L'*' || c == L'!' || c == L'%';
}

static bool isQuote(wchar_t c) { return c == L'\'' || c == L'"'; }

static void addSegment(std::vector<SyntaxSegment>& out, const std::wstring& text, WORD attr, const Color& color) {
    if (text.empty()) return;
    std::wstring ansi = ansiColor(color);
    if (!out.empty() && out.back().attr == attr && out.back().ansi == ansi) out.back().text += text;
    else out.push_back({text, attr, ansi});
}

std::vector<SyntaxSegment> highlightSyntax(const std::wstring& line, const ColorScheme& colors, bool color) {
    if (!color) return {{line, SYN_INPUT, L""}};
    std::vector<SyntaxSegment> out;
    size_t i = 0, n = line.size();
    bool commandPosition = true;
    while (i < n) {
        wchar_t c = line[i];
        if (iswspace(c)) {
            size_t j = i + 1;
            while (j < n && iswspace(line[j])) ++j;
            addSegment(out, line.substr(i, j - i), SYN_INPUT, colors.input);
            i = j;
            continue;
        }
        if (c == L'#' && (i == 0 || iswspace(line[i - 1]) || isDelimiter(line[i - 1]))) {
            addSegment(out, line.substr(i), SYN_COMMENT, colors.comment);
            break;
        }
        if (isQuote(c)) {
            wchar_t quote = c;
            addSegment(out, std::wstring(1, c), SYN_QUOTE, colors.quote);
            size_t j = i + 1, contentStart = j;
            while (j < n) {
                if (quote == L'"' && line[j] == L'`') { j += (j + 1 < n ? 2 : 1); continue; }
                if (line[j] == quote) {
                    if (j + 1 < n && line[j + 1] == quote) { j += 2; continue; }
                    break;
                }
                ++j;
            }
            addSegment(out, line.substr(contentStart, j - contentStart), SYN_STRING, colors.stringContent);
            if (j < n) {
                addSegment(out, std::wstring(1, line[j]), SYN_QUOTE, colors.quote);
                ++j;
            }
            i = j;
            commandPosition = false;
            continue;
        }
        if (c == L'$') {
            size_t j = i + 1;
            if (j < n && line[j] == L'{') {
                ++j;
                while (j < n && line[j] != L'}') ++j;
                if (j < n) ++j;
            } else {
                while (j < n && (iswalnum(line[j]) || line[j] == L'_' || line[j] == L':' ||
                                 line[j] == L'?' || line[j] == L'$' || line[j] == L'^' || line[j] == L'#')) ++j;
            }
            if (j > i + 1) {
                addSegment(out, line.substr(i, j - i), SYN_VARIABLE, colors.variable);
                i = j;
                commandPosition = false;
                continue;
            }
        }
        if (c == L'-' && (i == 0 || iswspace(line[i - 1]) || isDelimiter(line[i - 1])) &&
            i + 1 < n && (iswalpha(line[i + 1]) || line[i + 1] == L'-')) {
            size_t j = i + 1;
            while (j < n && !iswspace(line[j]) && !isDelimiter(line[j]) && !isQuote(line[j])) ++j;
            addSegment(out, line.substr(i, j - i), SYN_FLAG, colors.flag);
            i = j;
            commandPosition = false;
            continue;
        }
        if (iswdigit(c) && (i == 0 || !iswalnum(line[i - 1]))) {
            size_t j = i;
            while (j < n && (iswdigit(line[j]) || line[j] == L'.' || line[j] == L'x' || line[j] == L'X' ||
                             (iswalpha(line[j]) && j > i && (line[j - 1] == L'x' || line[j - 1] == L'X')))) ++j;
            addSegment(out, line.substr(i, j - i), SYN_NUMBER, colors.number);
            i = j;
            commandPosition = false;
            continue;
        }
        if (isDelimiter(c) || c == L'-') {
            size_t j = i + 1;
            if ((c == L'&' || c == L'|' || c == L'>' || c == L'<') && j < n && line[j] == c) ++j;
            addSegment(out, line.substr(i, j - i), SYN_OPERATOR, colors.op);
            i = j;
            commandPosition = (c == L'|' || c == L';' || c == L'&' || c == L'(' || c == L'{' || c == L'=');
            continue;
        }
        size_t j = i;
        while (j < n) {
            wchar_t d = line[j];
            if (iswspace(d) || isDelimiter(d) || isQuote(d) || d == L'$' || d == L'#') break;
            ++j;
        }
        if (j == i) {
            addSegment(out, line.substr(i, 1), SYN_INPUT, colors.input);
            ++i;
            commandPosition = false;
            continue;
        }
        addSegment(out, line.substr(i, j - i), commandPosition ? SYN_COMMAND : SYN_ARGUMENT, commandPosition ? colors.command : colors.argument);
        i = j;
        commandPosition = false;
    }
    if (out.empty()) out.push_back({L"", SYN_INPUT, ansiColor(colors.input)});
    return out;
}

