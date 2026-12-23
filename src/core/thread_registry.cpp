#include "core/thread_registry.h"

#include "core/game_callbacks.h"
#include "libraries/xam.h"

ThreadRegistry g_threadRegistry;
bool g_threadRegistryReady;

// 0x823ADCB8
void ThreadRegistry_Init()
{
    if (g_threadRegistryReady)
        return;

    RecursiveLock_Reset(&g_threadRegistry.lock);
    for (int32_t i = 0; i < kThreadSlotCount; ++i)
    {
        ThreadRecord& record = g_threadRegistry.records[i];
        record.handle = nullptr;
        record.threadId = kNoThreadId;
        record.slot = i;
    }
    g_threadRegistryReady = true;

    ThreadRecord& mainThread = g_threadRegistry.records[0];
    DuplicateHandle(kCurrentProcess, kCurrentThread, kCurrentProcess, &mainThread.handle, 0, 0, 0);
    mainThread.threadId = GetCurrentThreadId();
    mainThread.slot = 0;

    Hooks_Call(ThreadRegistry_GetSlot(GetCurrentThreadId()) + kCallbackThreadStart, 0);
}

// 0x8220F350
int32_t ThreadRegistry_GetSlot(uint32_t threadId)
{
    if (!g_threadRegistryReady)
        ThreadRegistry_Init();

    for (const ThreadRecord& record : g_threadRegistry.records)
    {
        if (record.threadId == threadId)
            return record.slot;
    }

    void* handle = kForeignThreadHandle;
    if (threadId == GetCurrentThreadId())
        handle = kCurrentThreadHandle;

    RecursiveLock_Enter(&g_threadRegistry.lock, 0, GetCurrentThreadId() + 1);

    // Records 0-5 are reserved; an unregistered thread takes the first free one after them.
    int32_t slot = kThreadSlotCount;
    for (int32_t i = 6; i < kThreadSlotCount; ++i)
    {
        ThreadRecord& record = g_threadRegistry.records[i];
        if (record.threadId == kNoThreadId)
        {
            record.handle = handle;
            record.threadId = threadId;
            slot = record.slot;
            break;
        }
    }

    RecursiveLock_Leave(&g_threadRegistry.lock);
    return slot;
}
