#ifndef NOMINMAX
#define NOMINMAX
#endif
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <shellapi.h>
#include <tlhelp32.h>

#include <algorithm>
#include <cwctype>
#include <filesystem>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {

struct Options {
    std::filesystem::path gameDir;
    std::filesystem::path luaApiDll;
    bool inject = true;
    bool waitForExit = true;
};

std::optional<std::wstring> LastErrorMessage(DWORD error) {
    wchar_t* message = nullptr;
    const DWORD size = FormatMessageW(
        FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS,
        nullptr,
        error,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
        reinterpret_cast<LPWSTR>(&message),
        0,
        nullptr);

    if (size == 0 || message == nullptr) return std::nullopt;

    std::wstring result(message, size);
    LocalFree(message);
    while (!result.empty() && (result.back() == L'\r' || result.back() == L'\n' || result.back() == L' ')) {
        result.pop_back();
    }
    return result;
}

std::filesystem::path CurrentDirectory() {
    std::vector<wchar_t> buffer(32768);
    const DWORD len = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
    if (len != 0 && len < buffer.size()) {
        return std::filesystem::path(std::wstring(buffer.data(), len)).parent_path();
    }

    std::vector<wchar_t> cwd(32768);
    const DWORD cwdLen = GetCurrentDirectoryW(static_cast<DWORD>(cwd.size()), cwd.data());
    if (cwdLen == 0 || cwdLen >= cwd.size()) return std::filesystem::current_path();
    return std::filesystem::path(std::wstring(cwd.data(), cwdLen));
}

std::wstring Lower(std::wstring value) {
    std::transform(value.begin(), value.end(), value.begin(), [](wchar_t ch) {
        return static_cast<wchar_t>(towlower(ch));
    });
    return value;
}

bool IsGameProcessName(const wchar_t* name) {
    return Lower(name ? name : L"") == L"gamemd.exe";
}

bool IsSpawnProcessName(const wchar_t* name) {
    return Lower(name ? name : L"") == L"gamemd-spawn.exe";
}

bool FindGameProcess(DWORD* outPid) {
    HANDLE snapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snapshot == INVALID_HANDLE_VALUE) return false;

    PROCESSENTRY32W entry{};
    entry.dwSize = sizeof(entry);

    bool found = false;
    if (Process32FirstW(snapshot, &entry)) {
        do {
            if (entry.th32ProcessID == GetCurrentProcessId()) continue;
            if (IsSpawnProcessName(entry.szExeFile)) continue;
            if (IsGameProcessName(entry.szExeFile)) {
                *outPid = entry.th32ProcessID;
                found = true;
                break;
            }
        } while (Process32NextW(snapshot, &entry));
    }

    CloseHandle(snapshot);
    return found;
}

bool WaitForGameProcess(DWORD* outPid, DWORD timeoutMs) {
    const DWORD start = GetTickCount();
    while (GetTickCount() - start < timeoutMs) {
        if (FindGameProcess(outPid)) return true;
        Sleep(100);
    }
    return false;
}

bool InjectDll(HANDLE process, const std::filesystem::path& dllPath, std::wstring& error) {
    std::wstring dll = dllPath.wstring();
    std::vector<wchar_t> dllBuffer(dll.begin(), dll.end());
    dllBuffer.push_back(L'\0');
    const SIZE_T bytes = dllBuffer.size() * sizeof(wchar_t);

    void* remotePath = VirtualAllocEx(process, nullptr, bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    if (remotePath == nullptr) {
        error = L"VirtualAllocEx failed: " + LastErrorMessage(GetLastError()).value_or(L"unknown");
        return false;
    }

    bool ok = false;
    HANDLE remoteThread = nullptr;

    do {
        SIZE_T written = 0;
        if (!WriteProcessMemory(process, remotePath, dllBuffer.data(), bytes, &written) || written != bytes) {
            error = L"WriteProcessMemory failed: " + LastErrorMessage(GetLastError()).value_or(L"unknown");
            break;
        }

        HMODULE kernel32 = GetModuleHandleW(L"kernel32.dll");
        if (kernel32 == nullptr) {
            error = L"GetModuleHandleW(kernel32.dll) failed";
            break;
        }

        FARPROC loadLibraryW = GetProcAddress(kernel32, "LoadLibraryW");
        if (loadLibraryW == nullptr) {
            error = L"GetProcAddress(LoadLibraryW) failed";
            break;
        }

        remoteThread = CreateRemoteThread(
            process,
            nullptr,
            0,
            reinterpret_cast<LPTHREAD_START_ROUTINE>(loadLibraryW),
            remotePath,
            0,
            nullptr);

        if (remoteThread == nullptr) {
            error = L"CreateRemoteThread failed: " + LastErrorMessage(GetLastError()).value_or(L"unknown");
            break;
        }

        if (WaitForSingleObject(remoteThread, INFINITE) != WAIT_OBJECT_0) {
            error = L"WaitForSingleObject(remote LoadLibraryW) failed: " + LastErrorMessage(GetLastError()).value_or(L"unknown");
            break;
        }

        DWORD remoteResult = 0;
        if (!GetExitCodeThread(remoteThread, &remoteResult)) {
            error = L"GetExitCodeThread failed: " + LastErrorMessage(GetLastError()).value_or(L"unknown");
            break;
        }

        if (remoteResult == 0) {
            error = L"LoadLibraryW inside target returned NULL; check DLL bitness, dependencies, and path";
            break;
        }

        ok = true;
    } while (false);

    if (remoteThread != nullptr) CloseHandle(remoteThread);
    VirtualFreeEx(process, remotePath, 0, MEM_RELEASE);
    return ok;
}

bool HasArg(int argc, wchar_t** argv, const wchar_t* name) {
    for (int i = 1; i < argc; ++i) {
        if (argv[i] && name == std::wstring(argv[i])) return true;
    }
    return false;
}

std::optional<std::wstring> ArgValue(int argc, wchar_t** argv, const wchar_t* name, bool& present) {
    present = false;
    const std::wstring wanted = name;
    const std::wstring prefix = wanted + L"=";

    for (int i = 1; i < argc; ++i) {
        if (!argv[i]) continue;
        const std::wstring arg = argv[i];
        if (arg == wanted) {
            present = true;
            if (i + 1 < argc && argv[i + 1]) return std::wstring(argv[i + 1]);
            return std::wstring();
        }
        if (arg.rfind(prefix, 0) == 0) {
            present = true;
            return arg.substr(prefix.size());
        }
    }
    return std::nullopt;
}

Options ParseOptions(int argc, wchar_t** argv) {
    Options opts;
    opts.gameDir = CurrentDirectory();

    bool present = false;

    if (auto value = ArgValue(argc, argv, L"--game", present); present && value && !value->empty()) {
        opts.gameDir = std::filesystem::path(*value);
    }

    if (auto value = ArgValue(argc, argv, L"--dll", present); present && value && !value->empty()) {
        opts.luaApiDll = std::filesystem::path(*value);
    }

    if (HasArg(argc, argv, L"--no-inject")) opts.inject = false;
    if (HasArg(argc, argv, L"--no-wait")) opts.waitForExit = false;
    if (HasArg(argc, argv, L"--gamemd-spawn")) {
        std::wcerr << L"Refusing gamemd-spawn.exe: target is always gamemd.exe.\n";
        ExitProcess(2);
    }

    opts.gameDir = std::filesystem::absolute(opts.gameDir).lexically_normal();

    if (opts.luaApiDll.empty()) {
        opts.luaApiDll = opts.gameDir / L"LuaAPI.dll";
    } else if (opts.luaApiDll.is_relative()) {
        opts.luaApiDll = std::filesystem::absolute(opts.gameDir / opts.luaApiDll).lexically_normal();
    }

    return opts;
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, LPWSTR, int) {
    int argc = 0;
    wchar_t** argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv == nullptr) return 2;

    Options opts = ParseOptions(argc, argv);
    LocalFree(argv);

    const std::filesystem::path gameExe = opts.gameDir / L"gamemd.exe";

    if (!std::filesystem::exists(gameExe)) {
        std::wcerr << L"gamemd.exe not found: " << gameExe.wstring() << L"\n";
        return 2;
    }

    if (opts.inject && !std::filesystem::exists(opts.luaApiDll)) {
        std::wcerr << L"LuaAPI.dll not found: " << opts.luaApiDll.wstring() << L"\n";
        return 2;
    }

    STARTUPINFOW si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};

    // Launch gamemd.exe itself, NOT the RA2MD.exe launcher stub.
    std::wstring commandLine = L"\"" + gameExe.wstring() + L"\"";
    std::vector<wchar_t> commandLineBuffer(commandLine.begin(), commandLine.end());
    commandLineBuffer.push_back(L'\0');

    const std::wstring gameDir = opts.gameDir.wstring();
    const BOOL created = CreateProcessW(
        gameExe.c_str(),
        commandLineBuffer.data(),
        nullptr,
        nullptr,
        FALSE,
        CREATE_UNICODE_ENVIRONMENT,
        nullptr,
        gameDir.c_str(),
        &si,
        &pi);

    if (!created) {
        std::wcerr << L"CreateProcessW(" << gameExe.wstring() << L") failed: "
                   << LastErrorMessage(GetLastError()).value_or(L"unknown") << L"\n";
        return 1;
    }

    DWORD gamePid = 0;
    bool haveGame = WaitForGameProcess(&gamePid, 30000);

    HANDLE gameProcess = nullptr;
    if (haveGame) {
        gameProcess = OpenProcess(
            PROCESS_CREATE_THREAD | PROCESS_QUERY_INFORMATION | PROCESS_VM_OPERATION | PROCESS_VM_WRITE | PROCESS_VM_READ | SYNCHRONIZE,
            FALSE,
            gamePid);
    }

    std::wstring error;
    bool injected = !opts.inject;

    if (opts.inject) {
        if (gameProcess == nullptr) {
            error = L"gamemd.exe not found or OpenProcess failed: " + LastErrorMessage(GetLastError()).value_or(L"unknown");
        } else {
            injected = InjectDll(gameProcess, opts.luaApiDll, error);
        }
    }

    if (!haveGame || (opts.inject && gameProcess == nullptr)) {
        injected = false;
    }

    int exitCode = 1;

    if (injected) {
        if (opts.waitForExit && gameProcess != nullptr) {
            if (WaitForSingleObject(gameProcess, INFINITE) == WAIT_OBJECT_0) {
                DWORD processExitCode = 0;
                if (GetExitCodeProcess(gameProcess, &processExitCode)) {
                    exitCode = static_cast<int>(processExitCode);
                } else {
                    exitCode = 1;
                }
            } else {
                exitCode = 1;
            }
        } else {
            exitCode = 0;
        }
    } else {
        std::wcerr << L"Custom launch failed; target gamemd.exe + LuaAPI.dll required: " << error << L"\n";
    }

    if (gameProcess != nullptr) CloseHandle(gameProcess);
    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return exitCode;
}
