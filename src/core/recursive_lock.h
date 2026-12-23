#pragma once

#include <atomic>
#include <cstdint>

#include "libraries/xam.h"

// Spin-then-wait recursive lock. The owner is a tag, which game code passes as thread id + 1.
struct RecursiveLock
{
    std::atomic<uint32_t> owner;
    std::atomic<int32_t> recursion;
    std::atomic<void*> event;
    std::atomic<int32_t> waiters;
};

void RecursiveLock_Enter(RecursiveLock* lock, int32_t spinCount, uint32_t ownerTag); // 0x8220EF68
void RecursiveLock_WaitAcquire(RecursiveLock* lock, uint32_t ownerTag);              // 0x823ADDF0
void RecursiveLock_Leave(RecursiveLock* lock);                                       // 0x8220F460
void* RecursiveLock_GetOrCreateEvent(RecursiveLock* lock);                           // 0x82252BA0
void RecursiveLock_Reset(RecursiveLock* lock);

// Holds a lock for a scope, with no spinning; the release is inlined.
class ScopedRecursiveLock
{
public:
    explicit ScopedRecursiveLock(RecursiveLock* target); // 0x821E9A98
    ~ScopedRecursiveLock();
    ScopedRecursiveLock(const ScopedRecursiveLock&) = delete;
    ScopedRecursiveLock& operator=(const ScopedRecursiveLock&) = delete;

private:
    RecursiveLock* lock;
};

// Enters a critical section for a scope; the game has both calls written out.
class ScopedCriticalSection
{
public:
    explicit ScopedCriticalSection(XCriticalSection* target) : section(target)
    {
        RtlEnterCriticalSection(section);
    }
    ~ScopedCriticalSection()
    {
        RtlLeaveCriticalSection(section);
    }
    ScopedCriticalSection(const ScopedCriticalSection&) = delete;
    ScopedCriticalSection& operator=(const ScopedCriticalSection&) = delete;

private:
    XCriticalSection* section;
};
