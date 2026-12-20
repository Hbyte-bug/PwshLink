#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"
#include <d3d11.h>
#include <string>
#include <vector>
#include "colors.h"
#include "util.h"

static ID3D11Device* g_pd3dDevice = nullptr;
static ID3D11DeviceContext* g_pd3dDeviceContext = nullptr;
static IDXGISwapChain* g_pSwapChain = nullptr;
static bool g_SwapChainOccluded = false;
static UINT g_ResizeWidth = 0, g_ResizeHeight = 0;
static ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;

bool CreateDeviceD3D(HWND hWnd);
void CleanupDeviceD3D();
void CreateRenderTarget();
void CleanupRenderTarget();
LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

static ImVec4 ToVec4(const Color& c) {
    return ImVec4(c.r / 255.0f, c.g / 255.0f, c.b / 255.0f, 1.0f);
}

static bool ColorRow(const char* label, Color& c) {
    float rgb[3] = { c.r / 255.0f, c.g / 255.0f, c.b / 255.0f };
    if (ImGui::ColorEdit3(label, rgb, ImGuiColorEditFlags_DisplayRGB)) {
        c.r = (int)(rgb[0] * 255.0f + 0.5f);
        c.g = (int)(rgb[1] * 255.0f + 0.5f);
        c.b = (int)(rgb[2] * 255.0f + 0.5f);
        return true;
    }
    return false;
}

static void Part(bool& first, const char* text, const Color& color) {
    if (!first) ImGui::SameLine(0, 0);
    ImGui::TextColored(ToVec4(color), "%s", text);
    first = false;
}

static void Preview(const ColorScheme& s) {
    bool first = true;
    Part(first, "PS ", s.promptPs);
    Part(first, "C:\\Users\\admin", s.promptPath);
    Part(first, "> ", s.promptSymbol);
    Part(first, "git", s.command);
    Part(first, " ", s.input);
    Part(first, "commit", s.argument);
    Part(first, " ", s.input);
    Part(first, "\"", s.quote);
    Part(first, "init0", s.stringContent);
    Part(first, "\"", s.quote);
    first = true;
    Part(first, "dsh", s.command);
    Part(first, " ", s.input);
    Part(first, "--version", s.flag);
    first = true;
    Part(first, "npm", s.command);
    Part(first, " ", s.input);
    Part(first, "view", s.argument);
    Part(first, " ", s.input);
    Part(first, "@deepseek-ai/dsh", s.argument);
    Part(first, " ", s.input);
    Part(first, "dist-tags", s.argument);
    first = true;
    Part(first, "# comment", s.comment);
}

static void SaveScheme(const std::wstring& path, ColorScheme& scheme, std::string& status) {
    scheme.preset = scheme.preset ? 1 : 0;
    status = saveColorScheme(path, scheme) ? "Saved. Restart pwshclink to apply." : "Save failed.";
}

static void DrawConfigWindow(ColorScheme& scheme, const std::wstring& path, std::string& status, bool& done) {
    ImGui::SetNextWindowPos(ImVec2(0, 0), ImGuiCond_FirstUseEver);
    ImGui::SetNextWindowSize(ImVec2(900, 760), ImGuiCond_FirstUseEver);
    if (!ImGui::Begin("PwshClink Color Configuration", nullptr, ImGuiWindowFlags_NoCollapse)) {
        ImGui::End();
        return;
    }

    ImGui::TextUnformatted("Choose a preset or edit any color. Preset 1 is the default Clink-bright scheme.");
    ImGui::TextUnformatted("The scheme is read when pwshclink.exe starts.");
    ImGui::Separator();

    int preset = scheme.preset;
    const char* presets[] = { "Preset 1 - Clink bright", "Custom" };
    if (ImGui::Combo("Preset", &preset, presets, 2)) {
        if (preset == 0) scheme = preset1();
        else scheme.preset = 1;
    }

    ImGui::BeginChild("colors_scroll", ImVec2(0, 330), ImGuiChildFlags_Borders);
    if (ImGui::BeginTable("syntax_colors", 2, ImGuiTableFlags_SizingStretchProp | ImGuiTableFlags_BordersInnerH)) {
        ImGui::TableSetupColumn("Role", ImGuiTableColumnFlags_WidthFixed, 240.0f);
        ImGui::TableSetupColumn("Color", ImGuiTableColumnFlags_WidthStretch);
        ImGui::TableHeadersRow();
        auto row = [&](const char* name, Color& c) {
            ImGui::TableNextRow();
            ImGui::TableNextColumn();
            ImGui::TextUnformatted(name);
            ImGui::TableNextColumn();
            std::string id = std::string("##") + name;
            if (ColorRow(id.c_str(), c)) scheme.preset = 1;
        };
        ImGui::SeparatorText("Input syntax");
        row("Command", scheme.command);
        row("Argument", scheme.argument);
        row("String content", scheme.stringContent);
        row("Quote characters", scheme.quote);
        row("Flags (-...)", scheme.flag);
        row("Variable", scheme.variable);
        row("Operator", scheme.op);
        row("Comment", scheme.comment);
        row("Number", scheme.number);
        row("Default input", scheme.input);
        ImGui::SeparatorText("Prompt");
        row("PS marker", scheme.promptPs);
        row("Path", scheme.promptPath);
        row("Prompt symbol", scheme.promptSymbol);
        row("Suggestion", scheme.suggestion);
        ImGui::EndTable();
    }
    ImGui::EndChild();

    ImGui::SeparatorText("Preview");
    ImGui::BeginChild("preview", ImVec2(0, 170), ImGuiChildFlags_Borders);
    Preview(scheme);
    ImGui::EndChild();

    ImGui::Separator();
    if (ImGui::Button("Save", ImVec2(120, 0))) SaveScheme(path, scheme, status);
    ImGui::SameLine();
    if (ImGui::Button("Reload", ImVec2(120, 0))) {
        ColorScheme loaded;
        if (loadColorScheme(path, loaded)) { scheme = loaded; status = "Reloaded."; }
        else status = "No saved file yet; using Preset 1.";
    }
    ImGui::SameLine();
    if (ImGui::Button("Reset Preset 1", ImVec2(160, 0))) {
        scheme = preset1();
        status = "Reset to Preset 1 (not saved yet).";
    }
    ImGui::SameLine();
    if (ImGui::Button("Close", ImVec2(120, 0))) done = true;

    if (!status.empty()) ImGui::TextUnformatted(status.c_str());
    ImGui::TextDisabled("Config: %ls", path.c_str());
    ImGui::End();
}

static void RunUi(ColorScheme& scheme, const std::wstring& path, std::string& status, bool& done) {
    bool first = true;
    while (!done) {
        MSG msg;
        while (::PeekMessage(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            ::TranslateMessage(&msg);
            ::DispatchMessage(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;
        if (g_SwapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) {
            ::Sleep(10);
            continue;
        }
        g_SwapChainOccluded = false;
        if (g_ResizeWidth != 0 && g_ResizeHeight != 0) {
            CleanupRenderTarget();
            g_pSwapChain->ResizeBuffers(0, g_ResizeWidth, g_ResizeHeight, DXGI_FORMAT_UNKNOWN, 0);
            g_ResizeWidth = g_ResizeHeight = 0;
            CreateRenderTarget();
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        if (first) { ImGui::SetWindowFocus("PwshClink Color Configuration"); first = false; }
        DrawConfigWindow(scheme, path, status, done);

        ImGui::Render();
        const float clear_color_with_alpha[4] = { 0.10f, 0.11f, 0.13f, 1.0f };
        g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_pd3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clear_color_with_alpha);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        HRESULT hr = g_pSwapChain->Present(1, 0);
        g_SwapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
    }
}

int wmain(int argc, wchar_t** argv) {
    std::wstring path = defaultColorSchemePath();
    for (int i = 1; i < argc; ++i) {
        if (std::wstring(argv[i]) == L"--colors" && i + 1 < argc) path = argv[++i];
        else if (std::wstring(argv[i]) == L"--help") {
            MessageBoxW(nullptr, L"pwshclink-color [--colors <file>]\n\nEdits the PwshClink input color scheme.", L"PwshClink Color", MB_OK | MB_ICONINFORMATION);
            return 0;
        }
    }
    ColorScheme scheme = preset1();
    loadColorScheme(path, scheme);
    std::string status;

    ImGui_ImplWin32_EnableDpiAwareness();
    float main_scale = ImGui_ImplWin32_GetDpiScaleForMonitor(::MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY));
    WNDCLASSEXW wc = { sizeof(wc), CS_CLASSDC, WndProc, 0L, 0L, GetModuleHandle(nullptr), nullptr, nullptr, nullptr, nullptr, L"PwshClinkColorWindow", nullptr };
    ::RegisterClassExW(&wc);
    HWND hwnd = ::CreateWindowW(wc.lpszClassName, L"PwshClink Color Configuration", WS_OVERLAPPEDWINDOW, 100, 100,
                                (int)(940 * main_scale), (int)(800 * main_scale), nullptr, nullptr, wc.hInstance, nullptr);
    if (!CreateDeviceD3D(hwnd)) {
        CleanupDeviceD3D();
        ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
        MessageBoxW(nullptr, L"Could not initialize Direct3D 11.", L"PwshClink Color", MB_ICONERROR);
        return 1;
    }
    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    ImGui::StyleColorsDark();
    ImGuiStyle& style = ImGui::GetStyle();
    style.ScaleAllSizes(main_scale);
    style.FontScaleDpi = main_scale;
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);

    bool done = false;
    RunUi(scheme, path, status, done);

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
    ::DestroyWindow(hwnd);
    ::UnregisterClassW(wc.lpszClassName, wc.hInstance);
    return 0;
}

bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd;
    ZeroMemory(&sd, sizeof(sd));
    sd.BufferCount = 2;
    sd.BufferDesc.Width = 0;
    sd.BufferDesc.Height = 0;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.SampleDesc.Quality = 0;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;
    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0, };
    HRESULT res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res == DXGI_ERROR_UNSUPPORTED)
        res = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr, createDeviceFlags, featureLevelArray, 2, D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (res != S_OK) return false;
    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain) { g_pSwapChain->Release(); g_pSwapChain = nullptr; }
    if (g_pd3dDeviceContext) { g_pd3dDeviceContext->Release(); g_pd3dDeviceContext = nullptr; }
    if (g_pd3dDevice) { g_pd3dDevice->Release(); g_pd3dDevice = nullptr; }
}

void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer = nullptr;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    if (pBackBuffer) {
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRenderTargetView);
        pBackBuffer->Release();
    }
}

void CleanupRenderTarget() {
    if (g_mainRenderTargetView) { g_mainRenderTargetView->Release(); g_mainRenderTargetView = nullptr; }
}

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return true;
    switch (msg) {
    case WM_SIZE:
        if (wParam == SIZE_MINIMIZED) return 0;
        g_ResizeWidth = (UINT)LOWORD(lParam);
        g_ResizeHeight = (UINT)HIWORD(lParam);
        return 0;
    case WM_SYSCOMMAND:
        if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
        break;
    case WM_DESTROY:
        ::PostQuitMessage(0);
        return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}
