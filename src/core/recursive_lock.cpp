#include "core/recursive_lock.h"

#include "libraries/xam.h"

// 0x8220EF68
void RecursiveLock_Enter(RecursiveLock* lock, int32_t spinCount, uint32_t ownerTag)
{
    int32_t tries = spinCount + 1;
    bool acquired = false;

    do
    {
        while (tries)
        {
            --tries;

            uint32_t previous = 0;
            if (lock->owner.compare_exchange_strong(previous, ownerTag) || previous == ownerTag)
            {
                lock->recursion.fetch_add(1);
                acquired = true;
                break;
            }

            if (!tries)
                break;
            SwitchToThread();
        }

        if (!acquired)
        {
            lock->waiters.fetch_add(1);
            if (lock->owner.load())
                WaitForSingleObject(RecursiveLock_GetOrCreateEvent(lock), kInfinite);
            lock->waiters.fetch_sub(1);
            tries = 1;
        }
    } while (!acquired);
}

// 0x823ADDF0. RecursiveLock_Enter with one spin and without the recursion count, for a caller that frees the owner
// itself.
void RecursiveLock_WaitAcquire(RecursiveLock* lock, uint32_t ownerTag)
{
    int32_t tries = 2;
    for (;;)
    {
        while (tries)
        {
            --tries;

            uint32_t previous = 0;
            if (lock->owner.compare_exchange_strong(previous, ownerTag))
                return;
            if (previous != ownerTag)
            {
                if (!tries)
                    break;
                SwitchToThread();
            }
        }

        lock->waiters.fetch_add(1);
        if (lock->owner.load())
            WaitForSingleObject(RecursiveLock_GetOrCreateEvent(lock), kInfinite);
        lock->waiters.fetch_sub(1);
        tries = 1;
    }
}

// 0x8220F460
void RecursiveLock_Leave(RecursiveLock* lock)
{
    if (lock->recursion.fetch_sub(1) - 1 != 0)
        return;

    lock->owner.store(0);
    if (lock->waiters.load() > 0)
        SetEvent(RecursiveLock_GetOrCreateEvent(lock));
}

// 0x82252BA0
void* RecursiveLock_GetOrCreateEvent(RecursiveLock* lock)
{
    void* event = lock->event.load();
    if (event)
        return event;

    void* created = CreateEventW(nullptr, 0, 0, nullptr);
    void* first = nullptr;
    if (lock->event.compare_exchange_strong(first, created))
        return created;

    // Another thread stored its event first.
    if (created)
        CloseHandle(created);
    return first;
}

// 0x821E9A98
ScopedRecursiveLock::ScopedRecursiveLock(RecursiveLock* target) : lock(target)
{
    RecursiveLock_Enter(lock, 0, GetCurrentThreadId() + 1);
}

ScopedRecursiveLock::~ScopedRecursiveLock()
{
    RecursiveLock_Leave(lock);
}

// Inlined where the game zeroes a lock's four words (Memory_Init, ThreadRegistry_Init).
void RecursiveLock_Reset(RecursiveLock* lock)
{
    lock->owner.store(0);
    lock->recursion.store(0);
    lock->event.store(nullptr);
    lock->waiters.store(0);
}
