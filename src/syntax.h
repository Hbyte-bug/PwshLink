#pragma once
#include <string>
#include <vector>
#include <windows.h>

struct SyntaxSegment {
    std::wstring text;
    WORD attr = 0;
    const wchar_t* ansi = nullptr;
};

std::vector<SyntaxSegment> highlightSyntax(const std::wstring& line, bool color);
