#pragma once
#include <string>
#include <vector>
#include <windows.h>
#include "colors.h"

struct SyntaxSegment {
    std::wstring text;
    WORD attr = 0;
    std::wstring ansi;
};

std::vector<SyntaxSegment> highlightSyntax(const std::wstring& line, const ColorScheme& colors, bool color);
