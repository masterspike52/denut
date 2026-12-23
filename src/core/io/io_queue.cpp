#include "core/io/io_queue.h"

#include "libraries/xam.h"

namespace
{
// 0x826CF1B0
void* AllocateBlock(void*, uint32_t size)
{
    return IoAllocBlock(size);
}

// 0x826CF220
void FreeBlock(void*, void* block)
{
    IoFree(block);
}
} // namespace

// Inlined into AsyncFileSystem_Init and Clone.
LockFreeIoQueue::LockFreeIoQueue(void* context_) : context(context_)
{
    XLockFreeCreateParams params = {};
    params.structureSize = sizeof(uint32_t) * 13;
    params.allocate = AllocateBlock;
    params.free = FreeBlock;
    params.context = context;
    XLockFreeCreate(&params, &queue);
}

// 0x822F6870
LockFreeIoQueue::~LockFreeIoQueue()
{
    if (queue)
    {
        XLockFreeDestroy(queue);
        queue = nullptr;
    }
}

// 0x821B1FA0
int32_t LockFreeIoQueue::Push(void* item, bool close)
{
    if (closed)
        return 1;
    if (close)
        closed.store(1);
    XLockFreeAddToQueue(queue, item);
    return 0;
}

// 0x822F6738. Doesn't wait: an empty queue fails and leaves *item null.
int32_t LockFreeIoQueue::Pop(void** item)
{
    void* popped = nullptr;
    *item = nullptr;
    const int32_t result = XLockFreeRemoveFromQueue(queue, &popped);
    if (result >= 0)
        *item = popped;
    return result;
}

// 0x8228FB30
bool LockFreeIoQueue::IsEmpty()
{
    return queue ? XLockFreeQueueIsEmpty(queue) != 0 : true;
}

// 0x822F6788
IoQueue* LockFreeIoQueue::Clone()
{
    return new LockFreeIoQueue(context);
}
