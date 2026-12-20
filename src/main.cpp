#include "editor.h"
#include "shell.h"
#include "util.h"
#include "completion.h"
#include "colors.h"
#include <windows.h>
#include <iostream>
#include <string>
#include <vector>
#include <algorithm>

static const wchar_t* kVersion = L"0.1.0";

static void writeLine(const std::wstring& text) {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    std::wstring s = text + L"\r\n";
    if (GetConsoleMode(out, &mode)) {
        DWORD written = 0;
        WriteConsoleW(out, s.data(), (DWORD)s.size(), &written, nullptr);
    } else {
        std::string bytes = wideToUtf8(text) + "\n";
        DWORD written = 0;
        WriteFile(out, bytes.data(), (DWORD)bytes.size(), &written, nullptr);
    }
}

static void writeError(const std::wstring& text) {
    HANDLE err = GetStdHandle(STD_ERROR_HANDLE);
    DWORD mode = 0;
    std::wstring s = text + L"\r\n";
    if (GetConsoleMode(err, &mode)) {
        DWORD written = 0;
        WriteConsoleW(err, s.data(), (DWORD)s.size(), &written, nullptr);
    } else {
        std::string bytes = wideToUtf8(text) + "\n";
        DWORD written = 0;
        WriteFile(err, bytes.data(), (DWORD)bytes.size(), &written, nullptr);
    }
}

static void clearConsole() {
    HANDLE out = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(out, &mode)) {
        CONSOLE_SCREEN_BUFFER_INFO csbi{};
        if (!GetConsoleScreenBufferInfo(out, &csbi)) return;
        COORD home{0, 0};
        DWORD cells = (DWORD)csbi.dwSize.X * (DWORD)csbi.dwSize.Y;
        DWORD written = 0;
        FillConsoleOutputCharacterW(out, L' ', cells, home, &written);
        FillConsoleOutputAttribute(out, 7, cells, home, &written);
        SetConsoleCursorPosition(out, home);
    } else {
        std::string bytes = "\x1b[2J\x1b[H";
        DWORD written = 0;
        WriteFile(out, bytes.data(), (DWORD)bytes.size(), &written, nullptr);
    }
}

static void printHelp() {
    writeLine(L"PwshClink - clink-style command line editing for PowerShell");
    writeLine(L"");
    writeLine(L"Usage: pwshclink [options]");
    writeLine(L"  --exec <code>            Run one PowerShell command and exit");
    writeLine(L"  --plain                  Read commands from stdin, run, exit");
    writeLine(L"  --complete <prefix>      Print completion candidates and exit");
    writeLine(L"  --list-commands          Print all loaded command names and exit");
    writeLine(L"  --history <file>         Use a specific history file");
    writeLine(L"  --colors <file>          Use a specific color scheme file");
    writeLine(L"  --shell <pwsh|powershell|path>  Select the PowerShell executable");
    writeLine(L"  --server <file>          Use a specific pwshclink-server.ps1");
    writeLine(L"  --max-history <n>        Number of history entries (default 5000)");
    writeLine(L"  --no-autosuggest         Disable history autosuggestions");
    writeLine(L"  --no-color               Disable prompt colors");
    writeLine(L"  -h, --help               Show this help");
    writeLine(L"  --version                Show version");
    writeLine(L"");
    writeLine(L"Interactive keys:");
    writeLine(L"  Tab                      Complete command / path");
    writeLine(L"  Up/Down                  History");
    writeLine(L"  Ctrl+R                   Reverse history search");
    writeLine(L"  Right at end             Accept autosuggestion");
    writeLine(L"  Shift+Enter              Continue on a new line");
    writeLine(L"  Ctrl+C                   Cancel line; Ctrl+D on empty line exits");
    writeLine(L"  Ctrl+L                   Clear screen");
    writeLine(L"");
    writeLine(L"Meta commands: :help  :history  :commands  :clear  :clear-history  :exit");
}

static std::wstring findServerScript(const std::wstring& explicitPath) {
    if (!explicitPath.empty() && GetFileAttributesW(explicitPath.c_str()) != INVALID_FILE_ATTRIBUTES) return explicitPath;
    std::wstring env = getEnv(L"PWSHCLINK_SERVER");
    if (!env.empty() && GetFileAttributesW(env.c_str()) != INVALID_FILE_ATTRIBUTES) return env;
    std::vector<std::wstring> candidates = {
        exeDir() + L"\\pwshclink-server.ps1",
        exeDir() + L"\\..\\scripts\\pwshclink-server.ps1",
        exeDir() + L"\\scripts\\pwshclink-server.ps1",
    };
    wchar_t cwd[MAX_PATH * 4];
    if (GetCurrentDirectoryW((DWORD)(sizeof(cwd) / sizeof(cwd[0])), cwd)) {
        candidates.push_back(std::wstring(cwd) + L"\\scripts\\pwshclink-server.ps1");
        candidates.push_back(std::wstring(cwd) + L"\\pwshclink-server.ps1");
    }
    for (const auto& c : candidates) {
        if (GetFileAttributesW(c.c_str()) != INVALID_FILE_ATTRIBUTES) return c;
    }
    return L"";
}

static std::wstring findShell(const std::wstring& requested) {
    if (!requested.empty()) {
        if (requested.find_first_of(L"\\/") != std::wstring::npos) return requested;
        std::wstring name = requested;
        if (name.find(L'.') == std::wstring::npos) name += L".exe";
        wchar_t buf[MAX_PATH * 4];
        DWORD n = SearchPathW(nullptr, name.c_str(), nullptr, (DWORD)(sizeof(buf) / sizeof(buf[0])), buf, nullptr);
        if (n) return buf;
        return L"";
    }
    wchar_t buf[MAX_PATH * 4];
    if (SearchPathW(nullptr, L"pwsh.exe", nullptr, (DWORD)(sizeof(buf) / sizeof(buf[0])), buf, nullptr)) return buf;
    if (SearchPathW(nullptr, L"powershell.exe", nullptr, (DWORD)(sizeof(buf) / sizeof(buf[0])), buf, nullptr)) return buf;
    std::wstring win = getEnv(L"SystemRoot") + L"\\System32\\WindowsPowerShell\\v1.0\\powershell.exe";
    if (GetFileAttributesW(win.c_str()) != INVALID_FILE_ATTRIBUTES) return win;
    return L"";
}

static bool readPlainLine(std::wstring& out) {
    HANDLE in = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(in, &mode)) {
        if (!std::getline(std::wcin, out)) return false;
    } else {
        std::string s;
        if (!std::getline(std::cin, s)) return false;
        if (!s.empty() && s.back() == '\r') s.pop_back();
        out = utf8ToWide(s);
    }
    return true;
}

static int runInteractive(PowerShellHost& host, History& history, const std::vector<std::wstring>& commands,
                          bool autosuggest, bool color, const ColorScheme& colors) {
    Editor editor(commands, history);
    editor.setAutosuggest(autosuggest);
    editor.setColor(color);
    editor.setColors(colors);
    writeLine(L"PwshClink " + std::wstring(kVersion) + L" - clink-style editing for PowerShell");
    writeLine(L"History: " + history.path());
    writeLine(L"Type :help for built-in commands; Shift+Enter for a new line.");
    std::wstring pending;
    bool continuation = false;
    while (true) {
        EditResult r = editor.readLine(host.cwd(), continuation);
        if (r.eof) break;
        if (r.interrupted) {
            pending.clear();
            continuation = false;
            continue;
        }
        if (r.continueLine) {
            pending += r.text;
            pending += L"\n";
            continuation = true;
            continue;
        }
        std::wstring code = continuation ? pending + r.text : r.text;
        pending.clear();
        continuation = false;
        if (trim(code).empty()) continue;
        if (code == L"exit" || code == L"quit" || code == L":exit" || code == L":quit") break;
        if (code == L":help") {
            printHelp();
            continue;
        }
        if (code == L":commands") {
            writeLine(L"Loaded " + std::to_wstring(commands.size()) + L" command names for completion.");
            continue;
        }
        if (code == L":history") {
            const auto& e = history.entries();
            size_t start = e.size() > 50 ? e.size() - 50 : 0;
            for (size_t i = start; i < e.size(); ++i) {
                writeLine(std::to_wstring(i + 1) + L"  " + e[i]);
            }
            continue;
        }
        if (code == L":clear") {
            clearConsole();
            continue;
        }
        if (code == L":clear-history") {
            history.clear();
            writeLine(L"History cleared.");
            continue;
        }
        if (code == L"cls" || code == L"clear") {
            clearConsole();
            continue;
        }
        history.add(code);
        std::wstring error;
        bool ok = host.execute(code, [](const std::wstring& line) { writeLine(line); }, error);
        if (!ok || !error.empty()) writeError(error.empty() ? L"PowerShell command failed." : error);
        if (!host.alive()) {
            writeError(L"PowerShell host exited.");
            break;
        }
    }
    return 0;
}

int wmain(int argc, wchar_t** argv) {
    std::wstring execCode;
    std::wstring historyArg;
    std::wstring colorsArg;
    std::wstring shellArg;
    std::wstring serverArg;
    std::wstring completeArg;
    bool plain = false;
    bool listCommands = false;
    bool haveExec = false;
    bool haveComplete = false;
    bool autosuggest = true;
    bool color = true;
    size_t maxHistory = 5000;

    for (int i = 1; i < argc; ++i) {
        std::wstring a = argv[i];
        if (a == L"-h" || a == L"--help") { printHelp(); return 0; }
        if (a == L"--version") { writeLine(L"pwshclink " + std::wstring(kVersion)); return 0; }
        if (a == L"--plain") { plain = true; continue; }
        if (a == L"--list-commands") { listCommands = true; continue; }
        if (a == L"--no-autosuggest") { autosuggest = false; continue; }
        if (a == L"--no-color") { color = false; continue; }
        if (a == L"--exec" && i + 1 < argc) { execCode = argv[++i]; haveExec = true; continue; }
        if (a == L"--history" && i + 1 < argc) { historyArg = argv[++i]; continue; }
        if (a == L"--colors" && i + 1 < argc) { colorsArg = argv[++i]; continue; }
        if (a == L"--shell" && i + 1 < argc) { shellArg = argv[++i]; continue; }
        if (a == L"--server" && i + 1 < argc) { serverArg = argv[++i]; continue; }
        if (a == L"--complete" && i + 1 < argc) { completeArg = argv[++i]; haveComplete = true; continue; }
        if (a == L"--max-history" && i + 1 < argc) {
            maxHistory = (size_t)_wtoi(argv[++i]);
            if (!maxHistory) maxHistory = 5000;
            continue;
        }
        writeError(L"Unknown option: " + a);
        printHelp();
        return 2;
    }

    std::wstring server = findServerScript(serverArg);
    if (server.empty()) {
        writeError(L"Could not find pwshclink-server.ps1. Put it next to pwshclink.exe or use --server.");
        return 2;
    }
    std::wstring shell = findShell(shellArg);
    if (shell.empty()) {
        writeError(L"Could not find pwsh.exe or powershell.exe.");
        return 2;
    }
    std::wstring historyPath = historyArg;
    if (historyPath.empty()) historyPath = getEnv(L"PWSHCLINK_HISTORY");
    if (historyPath.empty()) historyPath = appDataDir() + L"\\PwshClink\\history.txt";

    PowerShellHost host;
    std::wstring error;
    if (!host.start(shell, server, error)) {
        writeError(L"Failed to start PowerShell host: " + error);
        return 1;
    }

    std::vector<std::wstring> commands;
    if (!(plain || haveExec)) {
        std::wstring cmdError;
        if (!host.getCommands(commands, cmdError)) {
            if (!listCommands && !haveComplete) writeError(L"Warning: could not load command completion list: " + cmdError);
        }
    }

    if (listCommands) {
        for (const auto& c : commands) writeLine(c);
        host.stop();
        return 0;
    }
    if (haveComplete) {
        auto r = completeToken(completeArg, completeArg.size(), commands, host.cwd());
        for (const auto& c : r.candidates) writeLine(c);
        host.stop();
        return 0;
    }

    int result = 0;
    if (haveExec) {
        bool ok = host.execute(execCode, [](const std::wstring& line) { writeLine(line); }, error);
        if (!ok || !error.empty()) { writeError(error); result = 1; }
    } else if (plain) {
        std::wstring line;
        while (readPlainLine(line)) {
            if (trim(line).empty()) continue;
            if (line == L"exit" || line == L"quit") break;
            std::wstring err;
            bool ok = host.execute(line, [](const std::wstring& l) { writeLine(l); }, err);
            if (!ok || !err.empty()) { writeError(err); result = 1; }
            if (!host.alive()) break;
        }
    } else {
        History history(historyPath, maxHistory);
        history.load();
        std::wstring colorPath = colorsArg.empty() ? defaultColorSchemePath() : colorsArg;
        ColorScheme colors;
        loadColorScheme(colorPath, colors);
        result = runInteractive(host, history, commands, autosuggest, color, colors);
    }
    host.stop();
    return result;
}

