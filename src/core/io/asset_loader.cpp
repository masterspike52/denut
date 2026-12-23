#include "core/io/asset_loader.h"

#include <new>

#include "core/caff.h"
#include "core/io/asset_database.h"
#include "core/io/async_core.h"
#include "core/io/async_file_system.h"
#include "core/io/io_file.h"

namespace
{
// Inlined into both loaders' Poll: publishes a loaded Caff and its section sizes.
void PublishCaff(AssetLoader* loader, IoResult* out)
{
    loader->state->caff = loader->caff;
    void* address = nullptr;
    Caff_SymbolAddress(loader->caff, 1, &address);
    out->size.store(Caff_SectionSize(loader->caff, ".data"), std::memory_order_release);
    out->gpuSize.store(Caff_SectionSize(loader->caff, ".gpu"), std::memory_order_release);
    out->buffer.store(address, std::memory_order_release);
}

void FreeResult(IoResult* result)
{
    if (result)
        IoResult_Free_82294618(result);
}
} // namespace

// 0x826CF4A8
void LooseAssetState::ReleaseData()
{
    if (caff)
    {
        AsyncCore_ReleaseBuffer(core, caff, bufferOwner);
        caff = nullptr;
    }
}

// 0x826C21E8
uint32_t LooseAssetState::Size()
{
    return sizeof(LooseAssetState);
}

// 0x826CF4F0
void LooseAssetState::CloseFile()
{
    if (file)
    {
        AsyncCore_CloseFile(core, file);
        file = nullptr;
    }
}

// 0x82296258
void StreamedAssetState::ReleaseData()
{
    if (caff)
    {
        Caff_Free(caff);
        caff = nullptr;
    }
}

// 0x82299350
uint32_t StreamedAssetState::Size()
{
    return sizeof(StreamedAssetState);
}

void StreamedAssetState::CloseFile()
{
}

// Inlined into IndexedAssetDatabase_CreateLoader (0x82291EA0).
LooseAssetLoader::LooseAssetLoader(AssetDatabase* database_, IoFile* file_)
{
    database = database_;
    file = file_;
    core = database_->core;
    bufferOwner = file_->bufferOwner;
}

// 0x82294458
uint32_t LooseAssetLoader::Start(int32_t, void* userData)
{
    const uint32_t status = File_ReadAll(file, reinterpret_cast<void**>(&caff), &size, nullptr, userData,
                                         &openResult, &readResult, &closeResult);
    IoThread_Kick();
    return status;
}

// 0x822944B0. Waits for every command on the file, then reports the first failure of the three.
uint32_t LooseAssetLoader::Poll(FileManager*, IoResult* out)
{
    if (file->pendingCommands || file->pendingReads)
    {
        out->status.store(kIoPending, std::memory_order_release);
        return kIoPending;
    }

    if (caff)
    {
        PublishCaff(this, out);
        FreeResult(openResult);
        FreeResult(readResult);
        FreeResult(closeResult);
        return kIoSuccess;
    }

    uint32_t status = 1627; // ERROR_FUNCTION_FAILED
    if (openResult)
    {
        status = openResult->status;
        if (!status && readResult)
        {
            status = readResult->status;
            if (!status && closeResult)
                status = closeResult->status;
        }
        IoResult_Free_82294618(openResult);
    }
    FreeResult(readResult);
    FreeResult(closeResult);
    out->buffer.store(nullptr, std::memory_order_release);
    return status;
}

// 0x82294690
AssetState* LooseAssetLoader::CreateState(const AssetKey*, uintptr_t, void* memory)
{
    if (!memory)
        return nullptr;
    return new (memory) LooseAssetState(core, bufferOwner);
}

// 0x826C21E8
uint32_t LooseAssetLoader::StateSize()
{
    return sizeof(LooseAssetState);
}

void LooseAssetLoader::vf5()
{
}

// 0x822946D0
uint32_t StreamedAssetLoader::Start(int32_t priority, void* userData)
{
    const uint32_t status = AsyncCore_PostRead(core, file, 1, offset, readSize, nullptr,
                                               reinterpret_cast<void**>(&caff), &size, priority, nullptr,
                                               userData, &readResult);
    IoThread_Kick();
    return status;
}

// 0x82294738
uint32_t StreamedAssetLoader::Poll(FileManager*, IoResult* out)
{
    const uint32_t readStatus = readResult->status;
    if (readStatus == kIoPending || readStatus == kIoIncomplete)
    {
        out->status.store(kIoPending, std::memory_order_release);
        return kIoPending;
    }

    FreeResult(readResult);
    if (!caff)
    {
        out->buffer.store(nullptr, std::memory_order_release);
        return 2; // ERROR_FILE_NOT_FOUND
    }
    PublishCaff(this, out);
    out->status.store(kIoSuccess, std::memory_order_release);
    return kIoSuccess;
}

// 0x82294828
AssetState* StreamedAssetLoader::CreateState(const AssetKey*, uintptr_t, void* memory)
{
    if (!memory)
        return nullptr;
    return new (memory) StreamedAssetState;
}

// 0x82299350
uint32_t StreamedAssetLoader::StateSize()
{
    return sizeof(StreamedAssetState);
}

void StreamedAssetLoader::vf5()
{
}

// 0x82292C68
void AssetFileReader::Open(IoCallback callback, void* userData)
{
    if (opened)
        return;
    AsyncCore_PostOpen(g_asyncCore, file, priority, callback, userData, nullptr);
    opened = 1;
}

// 0x82B6D870
uint32_t AssetFileReader::IsOpen()
{
    return opened;
}

// 0x82292CC8
void AssetFileReader::Read(uint32_t offset, uint32_t size, void* buffer, void** outBuffer, uint32_t* outSize,
                           IoCallback callback, void* userData)
{
    if (opened)
        AsyncCore_PostRead(g_asyncCore, file, 0, offset, size, buffer, outBuffer, outSize, priority, callback,
                           userData, nullptr);
}

// 0x82292D38
void AssetFileReader::Close(IoCallback callback, void* userData)
{
    if (!opened)
        return;
    AsyncCore_PostClose(g_asyncCore, file, priority, callback, userData, nullptr);
    opened = 0;
}

// 0x82292D98
uint32_t AssetFileReader::FileSize()
{
    return opened ? file->size.load() : 0;
}
