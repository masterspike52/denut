#pragma once

#include <cstdarg>

struct RecursiveLock;

extern RecursiveLock g_consoleLock; // 0x82DE9800

// The debug console. Every sink in the shipped table (0x82D9C928) is null or an empty function, so what's printed to
// it only ends up in a buffer nothing reads.
void DebugConsole_PrintError(const char* format, ...);                    // 0x8229A018, in orange
void DebugConsole_PrintWarning(const char* format, ...);                         // 0x82222348, in red
void DebugConsole_Print(int channel, const char* format, ...);            // 0x822DD9C0
void DebugConsole_VPrintf(int channel, const char* format, va_list args); // 0x822DD7F8, what the three share

// Sends the text to an attached debugger.
void Debug_Printf(const char* format, ...);           // 0x822DDB70
void Debug_VPrintf(const char* format, va_list args); // 0x822DDA08
