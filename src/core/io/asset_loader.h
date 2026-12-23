#pragma once

#include <cstdint>

#include "core/io/io_alloc.h"
#include "core/io/io_command.h"

class AssetDatabase;
class AssetKey;
class AsyncCore;
class FileManager;
class IoFile;
struct Caff;

// Base vtable 0x8210F04C. Keeps a loaded asset's data alive until the asset is released.
class AssetState : public IoBlockAllocated
{
public:
    virtual ~AssetState() = default; // 0x82296210
    virtual void ReleaseData() = 0;
    virtual uint32_t Size() = 0;
    virtual void CloseFile() = 0;

    IoFile* file = nullptr;
    Caff* caff = nullptr;
};

// vtable 0x82166F50; 20 bytes in the game.
class LooseAssetState : public AssetState
{
public:
    LooseAssetState(AsyncCore* core_, int32_t bufferOwner_) : core(core_), bufferOwner(bufferOwner_) {}

    void ReleaseData() override; // 0x826CF4A8
    uint32_t Size() override;    // 0x826C21E8, 20 in the game
    void CloseFile() override;   // 0x826CF4F0

    AsyncCore* core;
    int32_t bufferOwner;
};

// vtable 0x8210F2BC; 12 bytes in the game.
class StreamedAssetState : public AssetState
{
public:
    void ReleaseData() override; // 0x82296258
    uint32_t Size() override;    // 0x82299350, 12 in the game
    void CloseFile() override;   // 0x824E3AD0, does nothing
};

// Base vtable 0x8210F174. Reads one asset file for a database.
class AssetLoader : public IoAllocated
{
public:
    virtual ~AssetLoader() = default; // 0x82293F58
    virtual uint32_t Start(int32_t priority, void* userData) = 0;
    virtual uint32_t Poll(FileManager* manager, IoResult* out) = 0;
    virtual AssetState* CreateState(const AssetKey* key, uintptr_t allocHint, void* memory) = 0;
    virtual uint32_t StateSize() = 0;
    virtual void vf5() = 0;

    AssetDatabase* database = nullptr;
    IoFile* file = nullptr;
    AssetState* state = nullptr;
    AsyncCore* core = nullptr;
    int32_t bufferOwner = 0;
    Caff* caff = nullptr; // filled in by the read
    uint32_t size = 0;
};

// vtable 0x8210F214; 44 bytes in the game. Opens, reads and closes a whole file.
class LooseAssetLoader : public AssetLoader
{
public:
    LooseAssetLoader(AssetDatabase* database_, IoFile* file_);

    uint32_t Start(int32_t priority, void* userData) override;                       // 0x82294458
    uint32_t Poll(FileManager* manager, IoResult* out) override;                      // 0x822944B0
    AssetState* CreateState(const AssetKey* key, uintptr_t allocHint, void* memory) override; // 0x82294690
    uint32_t StateSize() override;                                                    // 0x826C21E8
    void vf5() override;                                                              // 0x824E3AD0

    IoResult* openResult = nullptr;
    IoResult* readResult = nullptr;
    IoResult* closeResult = nullptr;
};

// vtable 0x8210F22C. Reads one range of a file that is already open.
class StreamedAssetLoader : public AssetLoader
{
public:
    uint32_t Start(int32_t priority, void* userData) override;                       // 0x822946D0
    uint32_t Poll(FileManager* manager, IoResult* out) override;                      // 0x82294738
    AssetState* CreateState(const AssetKey* key, uintptr_t allocHint, void* memory) override; // 0x82294828
    uint32_t StateSize() override;                                                    // 0x82299350
    void vf5() override;                                                              // 0x824E3AD0

    uint32_t offset = 0;
    uint32_t readSize = 0;
    IoResult* readResult = nullptr;
};

// vtable 0x8210F0F4, base 0x8210F0DC; 20 bytes in the game. Direct reads of one database file.
class AssetFileReader : public IoBlockAllocated
{
public:
    AssetFileReader(AssetDatabase* database_, IoFile* file_, int32_t priority_)
        : database(database_), file(file_), priority(priority_)
    {
    }
    virtual ~AssetFileReader() = default;                   // 0x82292BE0
    virtual void Open(IoCallback callback, void* userData); // 0x82292C68
    virtual uint32_t IsOpen();                              // 0x82B6D870
    virtual void Read(uint32_t offset, uint32_t size, void* buffer, void** outBuffer, uint32_t* outSize,
                      IoCallback callback, void* userData);     // 0x82292CC8
    virtual void Close(IoCallback callback, void* userData);    // 0x82292D38
    virtual uint32_t FileSize();                                // 0x82292D98

    AssetDatabase* database;
    IoFile* file;
    int32_t priority;
    uint32_t opened = 0;
};
