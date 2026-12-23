#include "game/font_cache_files.h"

#include <map>

#include "core/memory.h"
#include "libraries/font_cache.h"

uint32_t g_fontSectorSize = 2048; // 0x82D9E498
uint32_t g_fontReadStart;         // 0x82DE67F8

namespace
{
struct BlockPool // blocks are taken in order and never given back
{
    uint8_t* begin;
    uint8_t* next;
    uint8_t* end;
};
BlockPool s_smallPool; // 0x82E187E0, 0x82E187E4 and 0x82E187F0
BlockPool s_largePool; // 0x82E187E8, 0x82E187EC and 0x82E187F4
bool s_hasPools;       // 0x82E187DC

// 0x82E1B928. The open files, by FontCacheFile's path pointer.
std::map<const char*, void*> s_files;

constexpr uint32_t kGenericRead = 0x80000000;
constexpr uint32_t kShareRead = 1;
constexpr uint32_t kOpenExisting = 3;
constexpr uint32_t kOverlappedUnbuffered = 0x60000000; // FILE_FLAG_OVERLAPPED and FILE_FLAG_NO_BUFFERING
void* const kNoFile = reinterpret_cast<void*>(intptr_t{-1}); // INVALID_HANDLE_VALUE

// 0x822F3090. ReadFileEx leaves the event member to its caller, so it says here that the read is done.
void FontCacheFiles_OnReadComplete(uint32_t, uint32_t, XFileOverlapped* overlapped)
{
    overlapped->event = reinterpret_cast<void*>(uintptr_t{1});
}

void* Take(BlockPool& pool, uint32_t size)
{
    if (pool.next >= pool.end)
        return nullptr;
    void* const block = pool.next;
    pool.next += size;
    return block;
}

bool Owns(const BlockPool& pool, const void* block)
{
    return block >= pool.begin && block < pool.end;
}

BlockPool MakePool(uint32_t bytes)
{
    auto* const begin = static_cast<uint8_t*>(Mem_Alloc(bytes));
    return {begin, begin, begin + bytes};
}
} // namespace

void FontCache_CreatePools(uint32_t blockCount)
{
    s_smallPool = MakePool(blockCount * kFontCacheSmallBlock);
    s_largePool = MakePool(blockCount * kFontCacheLargeBlock);
    s_hasPools = true;
}

// 0x822F31D8
void* FontCache_Alloc(uint32_t size)
{
    void* block = nullptr;
    if (s_hasPools && size == kFontCacheSmallBlock)
        block = Take(s_smallPool, size);
    else if (s_hasPools && size == kFontCacheLargeBlock)
        block = Take(s_largePool, size);
    return block ? block : Mem_Alloc(size);
}

// 0x822F3270
void FontCache_Free(void* block)
{
    if (s_hasPools && (Owns(s_smallPool, block) || Owns(s_largePool, block)))
        return;
    Mem_Free(block);
}

// 0x822F30A0. Reads the end of each file once it's open and throws the data away.
void FontCacheFiles_Load()
{
    constexpr uint32_t kReadSize = 2048;
    s_files.clear();
    uint8_t index = 0;
    while (const FontCacheFile* const font = FontCache_util_82BEB3C0(index))
    {
        void* const file = CreateFileA(font->path, kGenericRead, kShareRead, nullptr, kOpenExisting,
                                       kOverlappedUnbuffered, nullptr);
        if (file != kNoFile)
        {
            const uint32_t size = GetFileSize(file, nullptr);
            void* const buffer = FontCache_Alloc(kReadSize);
            XFileOverlapped read{};
            read.offset = (size - 1) & ~(kReadSize - 1);
            if (ReadFileEx(file, buffer, kReadSize, &read, FontCacheFiles_OnReadComplete))
            {
                while (!*const_cast<void* volatile*>(&read.event))
                    SleepEx(1000, 1);
            }
            FontCache_Free(buffer);
            s_files.insert({font->path, file});
        }
        ++index;
    }
}

void FontCacheFiles_Close()
{
    for (const auto& [path, file] : s_files)
        CloseHandle(file);
    s_files.clear();
}

// 0x822F32C0
bool FontCache_ReadResourceAsync(const char* path, void* buffer, int32_t, uint32_t offset,
                                 XFileReadDone done)
{
    constexpr uint32_t kReadSize = 0x20000;
    const uint32_t size =
        g_fontSectorSize > kReadSize ? g_fontSectorSize : kReadSize / g_fontSectorSize * g_fontSectorSize;
    const auto found = s_files.find(path);
    void* const file = found != s_files.end() ? found->second : kNoFile;

    auto* const overlapped = static_cast<XFileOverlapped*>(FontCache_Alloc(sizeof(XFileOverlapped)));
    *overlapped = {};
    overlapped->offset = offset / g_fontSectorSize * g_fontSectorSize;
    g_fontReadStart = overlapped->offset;
    return ReadFileEx(file, buffer, size, overlapped, done) != 0;
}
