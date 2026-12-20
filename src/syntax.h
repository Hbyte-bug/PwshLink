#pragma once
#include <string>
#include <vector>
#include <windows.h>

struct SyntaxSegment {
    std::wstring text;
    WORD attr = 0;
};

std::vector<SyntaxSegment> highlightSyntax(const std::wstring& line, bool color);
