#include "core/debug_console.h"

#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>

#include "core/recursive_lock.h"
#include "core/thread_context.h"
#include "game/engine.h"
#include "libraries/xam.h"

RecursiveLock g_consoleLock; // 0x82DE9800

namespace
{
constexpr uint32_t kConsoleTextSize = 4096;
constexpr uint32_t kDebuggerConsole = 2; // with this one Debug_VPrintf prints to the console instead

// Colours, red in the top byte.
constexpr uint32_t kColourError = 0xFF8000FF;
constexpr uint32_t kColourWarning = 0xFF0000FF;
constexpr uint32_t kColourDebug = 0x0000FFFF;
constexpr uint32_t kColourDefault = 0x000000FF;

struct DebugConsoleSinks // 32 bytes in the game
{
    void (*unk00)();
    void (*unk04)();
    void (*print)(const char* text);  // 0x08
    void (*setChannel)(int channel);  // 0x0C
    void (*setColour)(uint32_t rgba); // 0x10
    void (*unk14)(int);
    void (*unk18)(int);
    void (*unk1C)(int);
};

// 0x824E3AD0, an empty function that many tables share.
void NoSink()
{
}

void PrintNothing(const char*)
{
}

// 0x82D9C928. No console prints anything.
DebugConsoleSinks s_sinks[3] = {
    {NoSink, NoSink, PrintNothing, nullptr, nullptr, nullptr, nullptr, nullptr},
    {NoSink, NoSink, PrintNothing, nullptr, nullptr, nullptr, nullptr, nullptr},
    {NoSink, NoSink, PrintNothing, nullptr, nullptr, nullptr, nullptr, nullptr},
};
uint32_t s_console;                   // 0x82DE97E8, which of s_sinks is used; nothing sets it
char s_consoleText[kConsoleTextSize]; // 0x82E2BAE8

// Inlined at each use.
void SetChannel(int channel)
{
    if (s_sinks[s_console].setChannel)
        s_sinks[s_console].setChannel(channel);
}

void SetColour(uint32_t rgba)
{
    if (s_sinks[s_console].setColour)
        s_sinks[s_console].setColour(rgba);
}
} // namespace

// 0x822DD7F8. Prints g_consolePrefix and the text. The text's size limit doesn't count the prefix.
void DebugConsole_VPrintf(int channel, const char* format, va_list args)
{
    RecursiveLock_WaitAcquire(&g_consoleLock, GetCurrentThreadId() + 1);
    sprintf_s(s_consoleText, kConsoleTextSize, "%s", g_consolePrefix);
    vsnprintf_s(s_consoleText + std::strlen(g_consolePrefix), kConsoleTextSize, kConsoleTextSize - 1, format, args);

    SetChannel(channel);
    if (s_sinks[s_console].print)
        s_sinks[s_console].print(s_consoleText);
    SetColour(kColourDefault);
    if (s_sinks[s_console].unk14)
        s_sinks[s_console].unk14(0);
    if (s_sinks[s_console].unk18)
        s_sinks[s_console].unk18(0);
    if (s_sinks[s_console].unk1C)
        s_sinks[s_console].unk1C(0);

    // RecursiveLock_Leave without the recursion count, which RecursiveLock_WaitAcquire doesn't raise.
    g_consoleLock.owner.store(0);
    if (g_consoleLock.waiters.load() > 0)
        SetEvent(RecursiveLock_GetOrCreateEvent(&g_consoleLock));
}

// 0x8229A018
void DebugConsole_PrintError(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    SetColour(kColourError);
    DebugConsole_VPrintf(3, format, args);
    SetColour(kColourDefault);
    va_end(args);
}

// 0x82222348
void DebugConsole_PrintWarning(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    SetColour(kColourWarning);
    DebugConsole_VPrintf(3, format, args);
    SetColour(kColourDefault);
    va_end(args);
}

// 0x822DD9C0
void DebugConsole_Print(int channel, const char* format, ...)
{
    va_list args;
    va_start(args, format);
    DebugConsole_VPrintf(channel, format, args);
    va_end(args);
}

// 0x822DDA08. Formats into the thread's own buffer.
void Debug_VPrintf(const char* format, va_list args)
{
    char* const text = reinterpret_cast<char*>(t_threadBlock30);
    vsprintf_s(text, kConsoleTextSize, format, args);
    if (s_console != kDebuggerConsole)
    {
        OutputDebugStringA(text);
        return;
    }

    SetChannel(1);
    if (s_sinks[s_console].unk18)
        s_sinks[s_console].unk18(0);
    SetColour(kColourDebug);
    DebugConsole_Print(1, "%s", text);
    SetChannel(1);
    SetColour(kColourDefault);
    if (s_sinks[s_console].unk18)
        s_sinks[s_console].unk18(0);
    SetChannel(0);
}

// 0x822DDB70
void Debug_Printf(const char* format, ...)
{
    va_list args;
    va_start(args, format);
    Debug_VPrintf(format, args);
    va_end(args);
}
