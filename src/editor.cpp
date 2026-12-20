#include "editor.h"
#include "completion.h"
#include "syntax.h"
#include "util.h"
#include <algorithm>
#include <cwctype>
#include <cstring>

static const WORD ATTR_DEFAULT = FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE;

Editor::Editor(std::vector<std::wstring> commands, History& history)
    : history_(history), colors_(preset1()), commands_(std::move(commands)) {
    hIn_ = GetStdHandle(STD_INPUT_HANDLE);
    hOut_ = GetStdHandle(STD_OUTPUT_HANDLE);
}

Editor::~Editor() { restore(); }

void Editor::enableRaw() {
    if (raw_) return;
    if (!GetConsoleMode(hIn_, &oldInMode_)) return;
    DWORD mode = oldInMode_;
    mode &= ~(ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT | ENABLE_PROCESSED_INPUT | ENABLE_MOUSE_INPUT | ENABLE_QUICK_EDIT_MODE);
    mode |= ENABLE_EXTENDED_FLAGS;
    if (SetConsoleMode(hIn_, mode)) raw_ = true;
}

void Editor::restore() {
    if (raw_) {
        SetConsoleMode(hIn_, oldInMode_);
        raw_ = false;
    }
    if (hOut_ && oldOutMode_) {
        SetConsoleMode(hOut_, oldOutMode_);
    }
}

void Editor::enableVt() {
    if (!oldOutMode_ && GetConsoleMode(hOut_, &oldOutMode_)) {
        if (SetConsoleMode(hOut_, oldOutMode_ | 0x0004)) vtEnabled_ = true;
    }
}

void Editor::writeRaw(const std::wstring& text) {
    if (text.empty()) return;
    DWORD written = 0;
    WriteConsoleW(hOut_, text.data(), (DWORD)text.size(), &written, nullptr);
}

void Editor::writeColored(const std::wstring& text, const Color& color, WORD fallbackAttr) {
    if (text.empty()) return;
    if (color_ && vtEnabled_) {
        writeRaw(ansiColor(color));
        writeRaw(text);
        writeRaw(L"\x1b[0m");
    } else {
        writeText(text, fallbackAttr);
    }
}

void Editor::writeText(const std::wstring& text, WORD attr) {
    if (text.empty()) return;
    if (color_) SetConsoleTextAttribute(hOut_, attr);
    DWORD written = 0;
    WriteConsoleW(hOut_, text.data(), (DWORD)text.size(), &written, nullptr);
    if (color_) SetConsoleTextAttribute(hOut_, ATTR_DEFAULT);
}

COORD Editor::drawPrompt(const std::wstring& cwd, bool continuation) {
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    GetConsoleScreenBufferInfo(hOut_, &csbi);
    if (continuation) {
        writeColored(L">> ", colors_.promptSymbol, ATTR_DEFAULT | FOREGROUND_INTENSITY);
        promptWidth_ = displayWidth(L">> ");
    } else {
        writeColored(L"PS ", colors_.promptPs, FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
        writeColored(cwd, colors_.promptPath, FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        writeColored(L"> ", colors_.promptSymbol, ATTR_DEFAULT | FOREGROUND_INTENSITY);
        promptWidth_ = displayWidth(L"PS ") + displayWidth(cwd) + displayWidth(L"> ");
    }
    GetConsoleScreenBufferInfo(hOut_, &csbi);
    lineStart_ = csbi.dwCursorPosition;
    return lineStart_;
}

bool Editor::readKey(Key& key) {
    for (;;) {
        INPUT_RECORD rec{};
        DWORD n = 0;
        if (!ReadConsoleInputW(hIn_, &rec, 1, &n) || n == 0) return false;
        if (rec.EventType != KEY_EVENT) continue;
        if (!rec.Event.KeyEvent.bKeyDown) continue;
        key.ch = rec.Event.KeyEvent.uChar.UnicodeChar;
        key.vk = rec.Event.KeyEvent.wVirtualKeyCode;
        key.state = rec.Event.KeyEvent.dwControlKeyState;
        return true;
    }
}

std::wstring Editor::computeSuggestion() const {
    if (!autosuggest_ || line_.empty() || cursor_ != line_.size()) return L"";
    for (auto it = history_.entries().rbegin(); it != history_.entries().rend(); ++it) {
        if (it->size() > line_.size() && startsWithCI(*it, line_)) return it->substr(line_.size());
    }
    return L"";
}

void Editor::refreshSuggestion() { suggestion_ = computeSuggestion(); }

void Editor::acceptSuggestion() {
    auto s = computeSuggestion();
    if (s.empty()) return;
    line_ += s;
    cursor_ = line_.size();
    suggestion_.clear();
}

void Editor::render() {
    refreshSuggestion();
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (!GetConsoleScreenBufferInfo(hOut_, &csbi)) return;
    int width = csbi.dwSize.X > 0 ? csbi.dwSize.X : 80;
    COORD start = lineStart_;
    DWORD cells = (DWORD)(width * 2);
    DWORD written = 0;
    FillConsoleOutputCharacterW(hOut_, L' ', cells, start, &written);
    FillConsoleOutputAttribute(hOut_, ATTR_DEFAULT, cells, start, &written);
    SetConsoleCursorPosition(hOut_, start);
    for (const auto& segment : highlightSyntax(line_, colors_, color_)) {
        if (color_ && vtEnabled_ && !segment.ansi.empty()) {
            writeRaw(segment.ansi);
            writeRaw(segment.text);
        } else {
            writeText(segment.text, segment.attr);
        }
    }
    if (color_ && vtEnabled_) writeRaw(L"\x1b[0m");
    if (!suggestion_.empty()) writeColored(suggestion_, colors_.suggestion, FOREGROUND_INTENSITY);
    int w = displayWidth(line_.substr(0, cursor_));
    int col = start.X + w;
    int row = start.Y + col / width;
    col %= width;
    if (row >= csbi.dwSize.Y) row = csbi.dwSize.Y - 1;
    SetConsoleCursorPosition(hOut_, { (SHORT)col, (SHORT)row });
}

void Editor::clearCurrentLine() {
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (!GetConsoleScreenBufferInfo(hOut_, &csbi)) return;
    COORD start = lineStart_;
    DWORD cells = (DWORD)((csbi.dwSize.X > 0 ? csbi.dwSize.X : 80) * 2);
    DWORD written = 0;
    FillConsoleOutputCharacterW(hOut_, L' ', cells, start, &written);
    FillConsoleOutputAttribute(hOut_, ATTR_DEFAULT, cells, start, &written);
    SetConsoleCursorPosition(hOut_, start);
}

void Editor::clearScreen() {
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    if (!GetConsoleScreenBufferInfo(hOut_, &csbi)) return;
    COORD home{0, 0};
    DWORD cells = (DWORD)csbi.dwSize.X * (DWORD)csbi.dwSize.Y;
    DWORD written = 0;
    FillConsoleOutputCharacterW(hOut_, L' ', cells, home, &written);
    FillConsoleOutputAttribute(hOut_, ATTR_DEFAULT, cells, home, &written);
    SetConsoleCursorPosition(hOut_, home);
}

void Editor::insertChar(wchar_t c) {
    line_.insert(line_.begin() + (ptrdiff_t)cursor_, c);
    ++cursor_;
}

void Editor::backspace() {
    if (cursor_ == 0) return;
    line_.erase(line_.begin() + (ptrdiff_t)(cursor_ - 1));
    --cursor_;
}

void Editor::deleteChar() {
    if (cursor_ < line_.size()) line_.erase(line_.begin() + (ptrdiff_t)cursor_);
}

void Editor::moveWordLeft() {
    while (cursor_ > 0 && iswspace(line_[cursor_ - 1])) --cursor_;
    while (cursor_ > 0 && !iswspace(line_[cursor_ - 1])) --cursor_;
}

void Editor::moveWordRight() {
    while (cursor_ < line_.size() && !iswspace(line_[cursor_])) ++cursor_;
    while (cursor_ < line_.size() && iswspace(line_[cursor_])) ++cursor_;
}

void Editor::historyPrev() {
    const auto& e = history_.entries();
    if (e.empty() || historyIndex_ == 0) return;
    if (historyIndex_ == e.size()) draft_ = line_;
    --historyIndex_;
    line_ = e[historyIndex_];
    cursor_ = line_.size();
}

void Editor::historyNext() {
    const auto& e = history_.entries();
    if (e.empty() || historyIndex_ >= e.size()) return;
    ++historyIndex_;
    if (historyIndex_ >= e.size()) {
        historyIndex_ = e.size();
        line_ = draft_;
    } else {
        line_ = e[historyIndex_];
    }
    cursor_ = line_.size();
}

void Editor::printCandidates(const std::vector<std::wstring>& items) {
    clearCurrentLine();
    writeText(L"\r\n");
    size_t limit = items.size() > 200 ? 200 : items.size();
    std::vector<std::wstring> shown(items.begin(), items.begin() + (ptrdiff_t)limit);
    CONSOLE_SCREEN_BUFFER_INFO csbi{};
    GetConsoleScreenBufferInfo(hOut_, &csbi);
    int width = csbi.dwSize.X > 0 ? csbi.dwSize.X : 80;
    writeText(formatColumns(shown, width));
    if (items.size() > limit) writeText(L"... " + std::to_wstring(items.size() - limit) + L" more\r\n");
    writeText(L"\r\n");
}

bool Editor::handleTab() {
    auto r = completeToken(line_, cursor_, commands_, currentCwd_);
    if (r.candidates.empty()) return false;
    if (r.candidates.size() == 1) {
        std::wstring repl = r.candidates[0];
        bool isDir = !repl.empty() && (repl.back() == L'\\' || (repl.back() == L'"' && repl.size() >= 2 && repl[repl.size() - 2] == L'\\'));
        if (!isDir) repl += L" ";
        line_.replace(r.start, r.end - r.start, repl);
        cursor_ = r.start + repl.size();
        return false;
    }
    auto lcp = longestCommonPrefix(r.candidates);
    if (lcp.size() > r.token.size()) {
        line_.replace(r.start, r.end - r.start, lcp);
        cursor_ = r.start + lcp.size();
        return false;
    }
    printCandidates(r.candidates);
    return true;
}

void Editor::reverseSearch() {
    std::wstring query;
    size_t found = std::wstring::npos;
    while (true) {
        clearCurrentLine();
        std::wstring label = L"(reverse-i-search)`" + query + L"': ";
        writeColored(label, colors_.promptPs, FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
        writeColored(line_, colors_.input, ATTR_DEFAULT | FOREGROUND_INTENSITY);
        Key k;
        if (!readKey(k)) return;
        if (k.vk == VK_RETURN) return;
        if (k.vk == VK_ESCAPE || (k.ch == 3)) return;
        if (k.vk == VK_BACK) {
            if (!query.empty()) query.pop_back();
            else return;
        } else if (k.ch >= 32) {
            query.push_back(k.ch);
        } else {
            continue;
        }
        if (query.empty()) continue;
        const auto& e = history_.entries();
        found = std::wstring::npos;
        for (size_t i = e.size(); i > 0; --i) {
            if (toLower(e[i - 1]).find(toLower(query)) != std::wstring::npos) {
                found = i - 1;
                break;
            }
        }
        if (found != std::wstring::npos) {
            line_ = e[found];
            cursor_ = line_.size();
        }
    }
}

EditResult Editor::readLine(const std::wstring& cwd, bool continuation) {
    enableRaw();
    enableVt();
    currentCwd_ = cwd;
    line_.clear();
    cursor_ = 0;
    suggestion_.clear();
    historyIndex_ = history_.entries().size();
    draft_.clear();
    drawPrompt(cwd, continuation);
    render();
    for (;;) {
        Key k;
        if (!readKey(k)) {
            EditResult r;
            r.eof = true;
            return r;
        }
        if (k.vk == VK_RETURN) {
            if (k.state & SHIFT_PRESSED) {
                writeText(L"\r\n");
                EditResult r;
                r.text = line_;
                r.continueLine = true;
                return r;
            }
            cursor_ = line_.size();
            render();
            writeText(L"\r\n");
            EditResult r;
            r.text = line_;
            return r;
        }
        if (k.ch == 3) {
            writeText(L"^C\r\n");
            EditResult r;
            r.interrupted = true;
            return r;
        }
        if (k.ch == 4) {
            if (line_.empty()) {
                writeText(L"\r\n");
                EditResult r;
                r.eof = true;
                return r;
            }
            deleteChar();
            render();
            continue;
        }
        if (k.ch == 12) {
            clearScreen();
            drawPrompt(cwd, continuation);
            render();
            continue;
        }
        if (k.vk == VK_TAB) {
            if (handleTab()) drawPrompt(cwd, continuation);
            render();
            continue;
        }
        if (k.ch == 18) {
            reverseSearch();
            clearCurrentLine();
            drawPrompt(cwd, continuation);
            render();
            continue;
        }
        if (k.vk == VK_UP || (k.ch == 16)) { historyPrev(); render(); continue; }
        if (k.vk == VK_DOWN || (k.ch == 14)) { historyNext(); render(); continue; }
        if (k.vk == VK_LEFT) {
            if (k.state & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) moveWordLeft();
            else if (cursor_ > 0) --cursor_;
            render();
            continue;
        }
        if (k.vk == VK_RIGHT) {
            if (k.state & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) moveWordRight();
            else if (cursor_ < line_.size()) ++cursor_;
            else if (cursor_ == line_.size()) acceptSuggestion();
            render();
            continue;
        }
        if (k.vk == VK_HOME || k.ch == 1) { cursor_ = 0; render(); continue; }
        if (k.vk == VK_END || k.ch == 5) {
            if (cursor_ == line_.size()) acceptSuggestion();
            else cursor_ = line_.size();
            render();
            continue;
        }
        if (k.vk == VK_DELETE) { deleteChar(); render(); continue; }
        if (k.vk == VK_BACK) {
            if (k.state & (LEFT_CTRL_PRESSED | RIGHT_CTRL_PRESSED)) {
                size_t old = cursor_;
                moveWordLeft();
                line_.erase(line_.begin() + (ptrdiff_t)cursor_, line_.begin() + (ptrdiff_t)old);
            } else {
                backspace();
            }
            render();
            continue;
        }
        if (k.ch == 21) { line_.erase(0, cursor_); cursor_ = 0; render(); continue; }
        if (k.ch == 11) { line_.erase(cursor_); render(); continue; }
        if (k.ch == 23) {
            size_t old = cursor_;
            moveWordLeft();
            line_.erase(line_.begin() + (ptrdiff_t)cursor_, line_.begin() + (ptrdiff_t)old);
            render();
            continue;
        }
        if (k.ch >= 32) {
            insertChar(k.ch);
            render();
            continue;
        }
    }
}


