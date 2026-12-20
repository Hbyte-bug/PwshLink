#pragma once
#include <string>
#include <vector>
#include <windows.h>

std::wstring utf8ToWide(const std::string& s);
std::string wideToUtf8(const std::wstring& s);
std::wstring toLower(std::wstring s);
std::wstring trim(const std::wstring& s);
bool startsWithCI(const std::wstring& s, const std::wstring& prefix);
std::wstring getEnv(const wchar_t* name, const std::wstring& def = L"");
std::wstring exeDir();
std::wstring appDataDir();
std::wstring ensureParentDir(const std::wstring& file);
std::wstring quoteArg(const std::wstring& arg);
int charWidth(wchar_t c);
int displayWidth(const std::wstring& s);
std::wstring escapeHistory(const std::wstring& s);
std::wstring unescapeHistory(const std::wstring& s);
std::vector<std::wstring> splitLines(const std::wstring& s);
std::wstring formatColumns(const std::vector<std::wstring>& items, int width);
std::wstring colorize(const std::wstring& text, WORD attr);
