#pragma once

#include <cstdint>
#include <cstring>
#include <limits>
#include <windows.h>

namespace LuaAPI {
namespace HookSafety {

enum class State { Ok, Detoured, ReadFailed };

struct Result {
    State state = State::Ok;
    uintptr_t detourTarget = 0;
};

inline bool EnvFlag(const char* name)
{
    char buf[16] = {};
    DWORD n = GetEnvironmentVariableA(name, buf, sizeof(buf));
    if (n == 0 || n >= sizeof(buf)) {
        return false;
    }
    const char c = buf[0];
    return c == '1' || c == 't' || c == 'T' || c == 'y' || c == 'Y';
}

// A foreign detour starts with E9 rel32 / E8 rel32 / FF /2 or /5.
// Return its real target so we can chain through it instead of letting
// MinHook copy a relative JMP into a trampoline at a different address,
// where that JMP points nowhere valid.
inline Result Inspect(uintptr_t addr)
{
    uint8_t bytes[5] = {};
    SIZE_T read = 0;

    if (!ReadProcessMemory(
            GetCurrentProcess(),
            reinterpret_cast<LPCVOID>(addr),
            bytes,
            sizeof(bytes),
            &read) ||
        read != sizeof(bytes)) {
        return { State::ReadFailed, 0 };
    }

    if (bytes[0] == 0xE9 || bytes[0] == 0xE8) {
        int32_t rel = 0;
        std::memcpy(&rel, bytes + 1, sizeof(rel));
        const uintptr_t target = addr + 5 + static_cast<uintptr_t>(static_cast<int64_t>(rel));
        return { State::Detoured, target };
    }

    if (bytes[0] == 0xFF) {
        // FF /4 or FF /5 through an absolute address in the next 4/6 bytes.
        uint32_t abs = 0;
        std::memcpy(&abs, bytes + 1, sizeof(abs));
        if (abs >= 0x00400000 && abs < 0x01000000) {
            return { State::Detoured, static_cast<uintptr_t>(abs) };
        }
    }

    return { State::Ok, 0 };
}

} // namespace HookSafety
} // namespace LuaAPI
