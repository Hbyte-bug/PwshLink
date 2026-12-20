#pragma once
#include <string>
#include <vector>
#include <functional>
#include <windows.h>

class PowerShellHost {
public:
    PowerShellHost();
    ~PowerShellHost();
    bool start(const std::wstring& shellExe, const std::wstring& serverScript, std::wstring& error);
    void stop();
    bool execute(const std::wstring& code, const std::function<void(const std::wstring&)>& onLine, std::wstring& error);
    bool getCommands(std::vector<std::wstring>& commands, std::wstring& error);
    bool alive() const;
    std::wstring cwd() const { return cwd_; }
private:
    bool readLine(std::string& line);
    bool sendCode(const std::wstring& code);
    HANDLE hIn_ = nullptr;
    HANDLE hOut_ = nullptr;
    HANDLE hProcess_ = nullptr;
    DWORD pid_ = 0;
    std::string buffer_;
    std::wstring cwd_;
    bool alive_ = false;
};
