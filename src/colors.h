#pragma once
#include <string>

struct Color {
    int r = 255;
    int g = 255;
    int b = 255;
};

struct ColorScheme {
    Color command;
    Color argument;
    Color stringContent;
    Color quote;
    Color flag;
    Color variable;
    Color op;
    Color comment;
    Color number;
    Color input;
    Color promptPs;
    Color promptPath;
    Color promptSymbol;
    Color suggestion;
    int preset = 0; // 0 = Preset 1 (Clink bright), 1 = Custom
};

ColorScheme preset1();
std::wstring defaultColorSchemePath();
bool loadColorScheme(const std::wstring& path, ColorScheme& out);
bool saveColorScheme(const std::wstring& path, const ColorScheme& scheme);
std::wstring ansiColor(const Color& color);
