#include "shell.h"
#include "util.h"
#include <vector>
#include <cstdint>

PowerShellHost::PowerShellHost() {
    wchar_t buf[MAX_PATH * 4];
    DWORD n = GetCurrentDirectoryW((DWORD)(sizeof(buf) / sizeof(buf[0])), buf);
    cwd_.assign(buf, n ? n : 0);
}

PowerShellHost::~PowerShellHost() { stop(); }

bool PowerShellHost::alive() const {
    if (!hProcess_ || !alive_) return false;
    return WaitForSingleObject(hProcess_, 0) == WAIT_TIMEOUT;
}

bool PowerShellHost::start(const std::wstring& shellExe, const std::wstring& serverScript, std::wstring& error) {
    SECURITY_ATTRIBUTES sa{};
    sa.nLength = sizeof(sa);
    sa.bInheritHandle = TRUE;
    HANDLE childInRead = nullptr, childInWrite = nullptr;
    HANDLE childOutRead = nullptr, childOutWrite = nullptr;
    if (!CreatePipe(&childInRead, &childInWrite, &sa, 0) ||
        !CreatePipe(&childOutRead, &childOutWrite, &sa, 0)) {
        error = L"CreatePipe failed";
        return false;
    }
    SetHandleInformation(childInWrite, HANDLE_FLAG_INHERIT, 0);
    SetHandleInformation(childOutRead, HANDLE_FLAG_INHERIT, 0);
    std::wstring cmd = quoteArg(shellExe) + L" -NoLogo -NoProfile -ExecutionPolicy Bypass -File " + quoteArg(serverScript);
    STARTUPINFOW si{};
    si.cb = sizeof(si);
    si.dwFlags = STARTF_USESTDHANDLES;
    si.hStdInput = childInRead;
    si.hStdOutput = childOutWrite;
    si.hStdError = childOutWrite;
    PROCESS_INFORMATION pi{};
    std::vector<wchar_t> cmdline(cmd.begin(), cmd.end());
    cmdline.push_back(L'\0');
    BOOL ok = CreateProcessW(shellExe.c_str(), cmdline.data(), nullptr, nullptr, TRUE, CREATE_NO_WINDOW, nullptr, nullptr, &si, &pi);
    CloseHandle(childInRead);
    CloseHandle(childOutWrite);
    if (!ok) {
        CloseHandle(childInWrite);
        CloseHandle(childOutRead);
        error = L"Could not start " + shellExe;
        return false;
    }
    CloseHandle(pi.hThread);
    hIn_ = childInWrite;
    hOut_ = childOutRead;
    hProcess_ = pi.hProcess;
    pid_ = pi.dwProcessId;
    alive_ = true;
    std::string line;
    while (readLine(line)) {
        if (line == std::string("\x1ePWSHCLINK:READY")) return true;
        if (line.rfind("\x1ePWSHCLINK:ERROR\t", 0) == 0) error = utf8ToWide(line.substr(17));
    }
    error = L"PowerShell host exited before it was ready.";
    stop();
    return false;
}

bool PowerShellHost::readLine(std::string& line) {
    for (;;) {
        size_t pos = buffer_.find('\n');
        if (pos != std::string::npos) {
            line = buffer_.substr(0, pos);
            buffer_.erase(0, pos + 1);
            if (!line.empty() && line.back() == '\r') line.pop_back();
            return true;
        }
        char chunk[4096];
        DWORD got = 0;
        if (!ReadFile(hOut_, chunk, sizeof(chunk), &got, nullptr) || got == 0) return false;
        buffer_.append(chunk, got);
    }
}

bool PowerShellHost::sendCode(const std::wstring& code) {
    std::string bytes = wideToUtf8(code);
    uint32_t len = (uint32_t)bytes.size();
    DWORD written = 0;
    if (!WriteFile(hIn_, &len, 4, &written, nullptr) || written != 4) return false;
    if (!bytes.empty() && (!WriteFile(hIn_, bytes.data(), (DWORD)bytes.size(), &written, nullptr) || written != bytes.size())) return false;
    return true;
}

bool PowerShellHost::execute(const std::wstring& code, const std::function<void(const std::wstring&)>& onLine, std::wstring& error) {
    if (!alive() || !sendCode(code)) { error = L"PowerShell host is not running."; return false; }
    std::string line;
    while (readLine(line)) {
        if (!line.empty() && line[0] == '\x1e') {
            if (line.rfind("\x1ePWSHCLINK:DONE", 0) == 0) return true;
            if (line.rfind("\x1ePWSHCLINK:PWD\t", 0) == 0) {
                cwd_ = utf8ToWide(line.substr(15));
                continue;
            }
            if (line.rfind("\x1ePWSHCLINK:ERROR\t", 0) == 0) {
                error = utf8ToWide(line.substr(17));
                continue;
            }
            continue;
        }
        onLine(utf8ToWide(line));
    }
    error = L"PowerShell host exited.";
    alive_ = false;
    return false;
}

bool PowerShellHost::getCommands(std::vector<std::wstring>& commands, std::wstring& error) {
    if (!alive() || !sendCode(L"__PWSHCLINK_COMMANDS__")) { error = L"PowerShell host is not running."; return false; }
    commands.clear();
    std::string line;
    while (readLine(line)) {
        if (!line.empty() && line[0] == '\x1e') {
            if (line.rfind("\x1ePWSHCLINK:DONE", 0) == 0) return true;
            if (line.rfind("\x1ePWSHCLINK:PWD\t", 0) == 0) cwd_ = utf8ToWide(line.substr(15));
            continue;
        }
        if (!line.empty()) commands.push_back(utf8ToWide(line));
    }
    error = L"PowerShell host exited.";
    alive_ = false;
    return false;
}

void PowerShellHost::stop() {
    if (hIn_) {
        sendCode(L"__PWSHCLINK_EXIT__");
        CloseHandle(hIn_);
        hIn_ = nullptr;
    }
    if (hProcess_) {
        if (WaitForSingleObject(hProcess_, 3000) == WAIT_TIMEOUT) TerminateProcess(hProcess_, 1);
        CloseHandle(hProcess_);
        hProcess_ = nullptr;
    }
    if (hOut_) {
        CloseHandle(hOut_);
        hOut_ = nullptr;
    }
    alive_ = false;
}



