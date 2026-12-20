#pragma once
#include <string>
#include <vector>
#include <windows.h>
#include "history.h"
#include "colors.h"

struct EditResult {
    std::wstring text;
    bool eof = false;
    bool interrupted = false;
    bool continueLine = false;
};

class Editor {
public:
    Editor(std::vector<std::wstring> commands, History& history);
    ~Editor();
    EditResult readLine(const std::wstring& cwd, bool continuation = false);
    void setCommands(const std::vector<std::wstring>& commands) { commands_ = commands; }
    void setAutosuggest(bool on) { autosuggest_ = on; }
    void setColor(bool on) { color_ = on; }
    void setColors(const ColorScheme& colors) { colors_ = colors; }

private:
    struct Key {
        wchar_t ch = 0;
        WORD vk = 0;
        DWORD state = 0;
    };

    bool readKey(Key& key);
    void enableRaw();
    void restore();
    void enableVt();
    void writeText(const std::wstring& text, WORD attr = 7);
    void writeRaw(const std::wstring& text);
    void writeColored(const std::wstring& text, const Color& color, WORD fallbackAttr);
    COORD drawPrompt(const std::wstring& cwd, bool continuation);
    void render();
    void refreshSuggestion();
    std::wstring computeSuggestion() const;
    void acceptSuggestion();
    void insertChar(wchar_t c);
    void backspace();
    void deleteChar();
    void moveWordLeft();
    void moveWordRight();
    void historyPrev();
    void historyNext();
    bool handleTab();
    void printCandidates(const std::vector<std::wstring>& items);
    void clearCurrentLine();
    void clearScreen();
    void reverseSearch();

    std::wstring line_;
    size_t cursor_ = 0;
    size_t historyIndex_ = 0;
    std::wstring draft_;
    std::wstring suggestion_;
    COORD lineStart_{0, 0};
    int promptWidth_ = 0;
    bool autosuggest_ = true;
    bool color_ = true;
    bool raw_ = false;
    bool vtEnabled_ = false;
    History& history_;
    ColorScheme colors_;
    std::vector<std::wstring> commands_;
    std::wstring currentCwd_;
    HANDLE hIn_ = nullptr;
    HANDLE hOut_ = nullptr;
    DWORD oldInMode_ = 0;
    DWORD oldOutMode_ = 0;
};

