#include "game/havok_block_pool.h"

#include "core/memory.h"
#include "libraries/xam.h"

HavokBlockPool* g_havokBlockPool; // 0x82DF1D24

namespace
{
constexpr uint32_t kRangeSize = 0x900000;
constexpr uint32_t kBinRangeSize = 0x180000;
constexpr uint32_t kPageSize = 0x10000;
constexpr int kBinCount = 6;
constexpr uint32_t kMaxBlockSize = 0x80;

void DoNothing(void*, uint32_t) // 0x824E3AD0
{
}
} // namespace

// 0x8228A560. Each bin gets 1.5 MB of the range; sizes up to 4 use bin 0, then one bin per power of two.
HavokBlockPool::HavokBlockPool()
    : pageCallback(DoNothing)
{
    uint8_t* range =
        static_cast<uint8_t*>(VirtualAlloc(nullptr, kRangeSize, kMemReserve | kMemLargePages, kPageReadWrite));
    rangeStart = range;
    rangeEnd = range + kRangeSize;
    uint32_t blockSize = 4;
    for (HavokBlockPoolBin& bin : bins)
    {
        RtlInitializeCriticalSection(&bin.lock);
        bin.nextPage = range;
        bin.rangeStart = range;
        bin.blockSize = blockSize;
        bin.rangeEnd = range + kBinRangeSize;
        bin.commitFlags = kMemCommit | kMemLargePages;
        bin.pageSize = kPageSize;
        bin.blocksPerPage = kPageSize / blockSize;
        blockSize *= 2;
        range += kBinRangeSize;
    }
    for (uint32_t size = 0; size <= kMaxBlockSize; ++size)
    {
        int32_t bin = 0;
        if (size > 4)
        {
            int32_t bits = 0;
            for (uint32_t rest = size - 1; rest; rest >>= 1)
                ++bits;
            bin = bits - 2;
        }
        binOfSize[size] = bin;
    }
}

// 0x8228A6B0
HavokBlockPool::~HavokBlockPool()
{
    VirtualFree(rangeStart, 0, kMemRelease);
}

void HavokBlockPool::operator delete(void* p)
{
    Mem_Free(p);
}

// 0x82348820. Commits the bin's next page, keeps its first block and frees the rest; null once the range is used.
void* HavokBlockPool_Refill(HavokBlockPoolBin* bin, HavokBlockPoolCallback callback)
{
    if (bin->nextPage == bin->rangeEnd)
    {
        callback(nullptr, 0);
        return nullptr;
    }
    RtlEnterCriticalSection(&bin->lock);
    void* block = InterlockedPopEntrySList(&bin->freeBlocks);
    if (!block && bin->nextPage != bin->rangeEnd)
    {
        auto* const page =
            static_cast<uint8_t*>(VirtualAlloc(bin->nextPage, bin->pageSize, bin->commitFlags, kPageReadWrite));
        callback(page, bin->pageSize);
        if (page)
        {
            for (uint32_t i = 0; i < bin->blocksPerPage; ++i)
            {
                uint8_t* const p = page + bin->blockSize * i;
                if (i)
                    InterlockedPushEntrySList(&bin->freeBlocks, reinterpret_cast<XSListEntry*>(p));
                else
                    block = p;
            }
            bin->nextPage += bin->pageSize;
        }
    }
    RtlLeaveCriticalSection(&bin->lock);
    return block;
}

// 0x82348420. Small blocks come from the pool while it exists; alignment is capped at 16.
void* HavokSystem_Alloc(uint32_t size, int32_t alignment)
{
    const uint32_t align = static_cast<uint32_t>(alignment >= 16 ? 16 : alignment);
    HavokBlockPool* const pool = g_havokBlockPool;
    if (pool && size <= kMaxBlockSize)
    {
        HavokBlockPoolBin* const bin = &pool->bins[pool->binOfSize[size]];
        void* block = InterlockedPopEntrySList(&bin->freeBlocks);
        if (!block)
            block = HavokBlockPool_Refill(bin, pool->pageCallback);
        return block;
    }
    if (align)
        return Mem_AllocAligned(size, align);
    return Mem_Alloc(size);
}

// 0x82348500. A block in the pool's range goes back to its bin, found by its sixth of the range.
void HavokSystem_Free(void* block)
{
    HavokBlockPool* const pool = g_havokBlockPool;
    auto* const p = static_cast<uint8_t*>(block);
    if (!pool || p < pool->rangeStart || p >= pool->rangeEnd)
    {
        Mem_Free(block);
        return;
    }
    const auto bin = static_cast<uint32_t>(kBinCount * static_cast<uint64_t>(p - pool->rangeStart) /
                                           static_cast<uint64_t>(pool->rangeEnd - pool->rangeStart));
    InterlockedPushEntrySList(&pool->bins[bin].freeBlocks, static_cast<XSListEntry*>(block));
}
