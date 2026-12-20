#include <windows.h>
#include <string>
#include <vector>
#include <cstdio>
#include <thread>
#include <chrono>

typedef void* HPCON;
typedef HRESULT (WINAPI *CreatePseudoConsoleFn)(COORD, HANDLE, HANDLE, DWORD, HPCON*);
typedef void (WINAPI *ClosePseudoConsoleFn)(HPCON);

int wmain(int argc, wchar_t** argv) {
    if (argc < 2) { std::wprintf(L"usage: conpty_smoke <exe> [input]\n"); return 2; }
    HANDLE inRead = nullptr, inWrite = nullptr, outRead = nullptr, outWrite = nullptr;
    SECURITY_ATTRIBUTES sa{sizeof(sa), nullptr, TRUE};
    CreatePipe(&inRead, &inWrite, &sa, 0);
    CreatePipe(&outRead, &outWrite, &sa, 0);
    HMODULE k = GetModuleHandleW(L"kernel32.dll");
    auto create = (CreatePseudoConsoleFn)GetProcAddress(k, "CreatePseudoConsole");
    auto close = (ClosePseudoConsoleFn)GetProcAddress(k, "ClosePseudoConsole");
    if (!create || !close) { std::wprintf(L"no ConPTY\n"); return 3; }
    HPCON hpc = nullptr;
    HRESULT hr = create(COORD{120, 30}, inRead, outWrite, 0, &hpc);
    if (FAILED(hr)) { std::wprintf(L"CreatePseudoConsole failed %08x\n", (unsigned)hr); return 4; }
    CloseHandle(inRead); CloseHandle(outWrite);

    STARTUPINFOEXW si{};
    si.StartupInfo.cb = sizeof(si);
    si.StartupInfo.dwFlags = STARTF_USESTDHANDLES;
    si.StartupInfo.hStdInput = nullptr;
    si.StartupInfo.hStdOutput = nullptr;
    si.StartupInfo.hStdError = nullptr;
    SIZE_T attrSize = 0;
    InitializeProcThreadAttributeList(nullptr, 1, 0, &attrSize);
    std::vector<BYTE> attr(attrSize);
    si.lpAttributeList = (LPPROC_THREAD_ATTRIBUTE_LIST)attr.data();
    if (!InitializeProcThreadAttributeList(si.lpAttributeList, 1, 0, &attrSize)) { std::wprintf(L"attr init failed\n"); return 5; }
    if (!UpdateProcThreadAttribute(si.lpAttributeList, 0, (DWORD_PTR)0x00020016, hpc, sizeof(hpc), nullptr, nullptr)) { std::wprintf(L"UpdateProcThreadAttribute failed %lu\n", GetLastError()); return 7; }

    std::wstring cmd = argv[1];
    if (cmd.find(L"pwshclink") != std::wstring::npos) cmd += L" --history D:\\agentWork\\pwshclink\\tests\\conpty-history.txt";
    std::vector<wchar_t> cmdline(cmd.begin(), cmd.end());
    cmdline.push_back(0);
    PROCESS_INFORMATION pi{};
    BOOL ok = CreateProcessW(nullptr, cmdline.data(), nullptr, nullptr, FALSE, EXTENDED_STARTUPINFO_PRESENT, nullptr, nullptr, &si.StartupInfo, &pi);
    DeleteProcThreadAttributeList(si.lpAttributeList);
    if (!ok) { std::wprintf(L"CreateProcess failed %lu\n", GetLastError()); return 6; }

    std::thread reader([&]() {
        char buf[4096];
        DWORD got = 0;
        while (ReadFile(outRead, buf, sizeof(buf), &got, nullptr) && got) {
            fwrite(buf, 1, got, stdout);
            fflush(stdout);
        }
    });
    Sleep(1200);
    const char* input = argc >= 3 ? nullptr : "Get-Date\r";
    if (input) {
        DWORD wr = 0;
        WriteFile(inWrite, input, (DWORD)strlen(input), &wr, nullptr);
        Sleep(2000);
        const char* ex = "exit\r";
        WriteFile(inWrite, ex, (DWORD)strlen(ex), &wr, nullptr);
    } else {
        std::wstring wi = argv[2];
        std::string u = std::string(wi.begin(), wi.end());
        DWORD wr = 0;
        WriteFile(inWrite, u.data(), (DWORD)u.size(), &wr, nullptr);
        Sleep(1200);
        const char* ex = "exit\r";
        WriteFile(inWrite, ex, (DWORD)strlen(ex), &wr, nullptr);
    }
    WaitForSingleObject(pi.hProcess, 8000);
    if (WaitForSingleObject(pi.hProcess, 0) == WAIT_TIMEOUT) TerminateProcess(pi.hProcess, 1);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    CloseHandle(inWrite);
    ClosePseudoConsole(hpc);
    reader.join();
    CloseHandle(outRead);
    return 0;
}


