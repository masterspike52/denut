#include "core/io/bundle_database.h"

#include <cstring>
#include <new>

#include "core/asset_id_list.h"
#include "core/asset_key.h"
#include "core/asset_name_filter.h"
#include "core/asset_names.h"
#include "core/caff.h"
#include "core/io/async_core.h"
#include "core/io/async_file_system.h"
#include "core/io/file_manager.h"
#include "core/io/file_streamer.h"
#include "core/io/io_file.h"
#include "core/memory.h"
#include "core/string_util.h"
#include "game/asset_bundle.h"
#include "game/asset_handlers.h"
#include "game/loading_screen.h"
#include "game/model_instance.h"
#include "game/model_textures.h"
#include "game/resource_sections.h"
#include "libraries/xam.h"

namespace
{
constexpr const char* kBundleDirectory = "bundle\\";
constexpr uint32_t kErrorFileNotFound = 2; // ERROR_FILE_NOT_FOUND
constexpr uint32_t kErrorBadFormat = 11;   // ERROR_BAD_FORMAT, a stale version

// The window around 281.41 each Poll also accepts; the two differ by one float step.
constexpr float kBundleOldMin = 0x1.1968B4p+8f; // 281.40897
constexpr float kBundleOldMax = 0x1.196938p+8f; // 281.41101
constexpr float kStreamOldMin = 0x1.1968B6p+8f; // 281.40900
constexpr float kStreamOldMax = 0x1.19693Ap+8f; // 281.41104

// Inlined into both Polls: within 0.001 of the type's current version, or in the old window.
bool IsLoadableVersion(float version, const char* typeName, float oldMin, float oldMax)
{
    const float current = AssetType_GetVersionByName(typeName);
    if (version >= current - 0.001f && version <= current + 0.001f)
        return true;
    return version >= oldMin && version <= oldMax;
}

void FreeResult(IoResult* result)
{
    if (result)
        IoResult_Delete(result);
}

// Inlined into both Polls: mounts a dependency from the I/O thread, as FileManager_AddDatabase does.
void PostDependency(FileManager* manager, AssetDatabase* database, IoCallback callback, void* userData)
{
    IoResult* result = IoResult_CreateAutoFree(nullptr);
    auto* request = new AddDatabaseRequest(callback, userData, result, 1);
    request->database = database;
    request->Begin(manager);
    manager->active.push_back(request);
}

const BundleEntry* EntriesOf(const BundleHeader* header)
{
    return reinterpret_cast<const BundleEntry*>(Caff_Pointer(header->entries));
}

const AssetId* DependenciesOf(const BundleHeader* header)
{
    return reinterpret_cast<const AssetId*>(Caff_Pointer(header->dependencies));
}
} // namespace

// 0x8228FDA8. The event is manual reset, so every wait after Poll finishes passes.
BundleDatabase::BundleDatabase(const char* directory_, IoFile* file_, uint8_t id_, uint32_t deviceIndex_,
                               uint32_t sortKey_, int32_t priority_, const AssetId* bundleId_, AsyncCore* core_,
                               BundleOwner* owner_, void* storageData_)
    : file(file_), event(CreateEventW(nullptr, 1, 0, nullptr)), owner(owner_), bundleId(*bundleId_),
      storageData(storageData_), fromStorage(storageData_ != nullptr)
{
    id = id_;
    sortKey = sortKey_;
    priority = priority_;
    core = core_;
    deviceIndex = deviceIndex_;
    String_CopyTruncated(directory, sizeof(directory), directory_);
}

// 0x8228FF40. The event is never closed, though every clone makes a new one.
BundleDatabase::~BundleDatabase()
{
    if (assets)
        Mem_Free(assets);
}

// 0x8228FFB8
AssetDatabase* BundleDatabase::Clone()
{
    return new BundleDatabase(directory, file, id, deviceIndex, sortKey, priority, &bundleId, core, owner,
                              storageData);
}

// 0x82290020. Reads the whole bundle as a Caff; one from storage is parsed by Poll instead.
uint32_t BundleDatabase::Start()
{
    if (fromStorage)
        return kIoPending;

    context = {};
    uint32_t status = AsyncCore_PostOpen(core, file, priority, nullptr, &context, &openResult);
    if (!status)
    {
        status = AsyncCore_PostRead(core, file, file->bufferOwner, 0, 0, nullptr, nullptr, nullptr, priority,
                                    nullptr, &context, &readResult);
        if (!status)
            status = AsyncCore_PostClose(core, file, priority, nullptr, &context, &closeResult);
    }
    IoThread_Kick();
    if (!status)
        return kIoPending;
    if (status != kIoPending && status != kIoIncomplete)
        SetEvent(event);
    return status;
}

// 0x82290118. Waits for the streamer to let go of every asset before the Caff goes.
void BundleDatabase::Stop()
{
    if (header)
    {
        const AssetId* dependencies = DependenciesOf(header);
        for (uint32_t i = 0; i < header->dependencyCount; ++i)
            BundleSlots_Release(&dependencies[i]);
    }

    while (FileStreamer_HasPending(&g_fileManager->streamer, g_fileManager, 1))
    {
        FileStreamer_Pump(&g_fileManager->streamer, g_fileManager);
        IoThread_Kick();
    }

    if (caff)
    {
        if (fromStorage)
            Caff_Free(caff);
        else
            AsyncCore_ReleaseBuffer(core, caff, file->bufferOwner);
    }
    if (file)
        AsyncCore_CloseFile(core, file);
}

// 0x82290508. Parses the Caff, then mounts each dependency and waits for all of them before setting the event.
// A dependency that fails to load is never counted, so the bundle stays pending.
uint32_t BundleDatabase::Poll(FileManager* manager)
{
    if (dependenciesPosted)
    {
        if (dependenciesPosted != dependenciesLoaded)
            return kIoPending;
        SetEvent(event);
        return kIoSuccess;
    }

    uint32_t status = kIoSuccess;
    bool loaded = false;
    if (fromStorage)
    {
        void* data = storageData;
        uint32_t dataSize = 0;
        uint32_t gpuSize = 0;
        void* unk3 = nullptr;
        caff = Caff_HasCaffMagic(data)
                   ? BundleDatabase_LoadFromMemory(&storageData, &dataSize, &gpuSize, &unk3, false)
                   : nullptr;
        Asset_Release(data);
        storageData = nullptr;
        loaded = true;
    }
    else
    {
        // The open's failure wins over the read's; the close's counts only when the read succeeded.
        status = closeResult->status;
        if (status == kIoPending || status == kIoIncomplete)
            return status;
        if (const uint32_t readStatus = readResult->status)
        {
            const uint32_t openStatus = openResult->status;
            status = openStatus ? openStatus : readStatus;
        }
        else if (!status)
        {
            caff = static_cast<Caff*>(readResult->buffer.load());
            loaded = true;
        }
    }

    // Reads through null when there's no Caff: storage data that isn't one, or a failed load.
    if (loaded)
    {
        void* address = nullptr;
        Caff_SymbolAddress(caff, Caff_SymbolCount(caff), &address);
        header = static_cast<BundleHeader*>(address);
        if (IsLoadableVersion(header->version, "bundle", kBundleOldMin, kBundleOldMax))
        {
            const BundleEntry* bundleEntries = EntriesOf(header);
            for (uint32_t i = 0; i < header->entryCount; ++i)
                entries.insert({bundleEntries[i].id, &bundleEntries[i]});
        }
        else
        {
            status = kErrorBadFormat;
        }
    }

    if (!fromStorage)
    {
        FreeResult(openResult);
        FreeResult(readResult);
        FreeResult(closeResult);
    }

    if (status == kIoPending || status == kIoIncomplete)
        return status;
    if (status)
    {
        SetEvent(event);
        return status;
    }

    const AssetId* dependencies = DependenciesOf(header);
    for (uint32_t i = 0; i < header->dependencyCount; ++i)
    {
        uint8_t slot = 0xFF;
        char path[kIoPathSize];
        AssetBundle_BuildPath(path, dependencies[i]);
        if (!BundleSlots_Acquire(owner, &dependencies[i], &slot, true))
            continue;

        auto* dependencyContext = static_cast<AssetRequestData*>(Mem_Alloc(sizeof(AssetRequestData)));
        std::memset(dependencyContext, 0, sizeof(AssetRequestData));
        dependencyContext->parent = this;
        dependencyContext->slot = slot;

        IoFileDesc desc;
        desc.bufferOwner = 1;
        desc.path = path;
        IoFile* dependencyFile =
            AsyncCore_OpenFile(g_asyncCore, desc, reinterpret_cast<uintptr_t>(dependencyContext));
        auto* dependency = new BundleDatabase(kBundleDirectory, dependencyFile, slot, 0, 0, 2, &dependencies[i],
                                              g_asyncCore, owner, nullptr);
        PostDependency(manager, dependency, BundleDependency_OnLoaded, dependencyContext);
        ++dependenciesPosted;
    }

    if (dependenciesPosted)
        return kIoPending;
    SetEvent(event);
    return kIoSuccess;
}

// 0x82290C30. Waits for Poll; files from 0x83 and UPDATE: are kept, anything else is replaced.
void BundleDatabase::Resolve(const AssetKey* key, IoFile* currentFile, AssetDatabase* currentDatabase,
                             IoFile** outFile, AssetDatabase** outDatabase, uintptr_t)
{
    WaitForSingleObject(event, kInfinite);
    if (currentDatabase && (currentDatabase->id == kAssetDatabaseDlc || currentDatabase->id == kAssetDatabaseUpdate))
    {
        *outDatabase = currentDatabase;
        *outFile = currentFile;
        return;
    }

    auto it = entries.find(key->id);
    if (it == entries.end())
    {
        *outFile = currentFile;
        *outDatabase = currentDatabase;
        return;
    }

    if (currentDatabase)
        currentDatabase->ReleaseFile(currentFile);

    IoFileDesc desc;
    desc.revision = header->revision;
    auto* resolved = new EntryFile(desc);
    resolved->entry = it->second->symbol;
    resolved->assetId = key->id;
    *outFile = resolved;
    *outDatabase = this;
}

void BundleDatabase::vf6()
{
}

void BundleDatabase::vf7()
{
}

// 0x82290E68. Only assets with a known name are listed, even with an empty filter.
uint32_t BundleDatabase::CollectMatching(const AssetNameFilter* filter, AssetIdList** list)
{
    WaitForSingleObject(event, kInfinite);
    AssetIdList* const out = *list;
    const BundleEntry* bundleEntries = EntriesOf(header);
    for (uint32_t i = 0; i < header->entryCount; ++i)
    {
        const AssetId* entryId = &bundleEntries[i].id;
        if (!AssetNames_Find(entryId))
            continue;
        if (!filter->count || AssetNameFilter_Matches(AssetNames_Find(entryId), filter->count, filter->tokens))
            AssetIdList_Add(out, entryId);
    }
    return kIoSuccess;
}

// 0x82290F20
uint32_t BundleDatabase::CollectByType(uint32_t type, AssetIdList** list)
{
    WaitForSingleObject(event, kInfinite);
    AssetIdList* const out = *list;
    const BundleEntry* bundleEntries = EntriesOf(header);
    for (uint32_t i = 0; i < header->entryCount; ++i)
    {
        if (AssetId_GetType(bundleEntries[i].id) == type)
            AssetIdList_Add(out, &bundleEntries[i].id);
    }
    return kIoSuccess;
}

// 0x82290FB8. Whether the other bundle is one of this one's dependencies.
bool BundleDatabase::DependsOn(const BundleDatabase* other)
{
    const AssetId* const dependencies = DependenciesOf(header);
    for (uint32_t i = 0; i < header->dependencyCount; ++i)
    {
        if (Movie_SameAsset(&dependencies[i], &other->bundleId))
            return true;
    }
    return false;
}

// 0x821DDD18
bool BundleDatabase::Contains(const AssetKey* key)
{
    WaitForSingleObject(event, kInfinite);
    return entries.count(key->id) != 0;
}

// 0x82290E00
AssetLoader* BundleDatabase::CreateLoader(IoFile* file_)
{
    auto* loader = new BundleAssetLoader;
    loader->database = this;
    loader->file = file_;
    return loader;
}

// 0x82297AD0
void BundleDatabase::DestroyLoader(AssetLoader* loader)
{
    delete loader;
}

// 0x82297AD0
void BundleDatabase::ReleaseFile(IoFile* file_)
{
    delete file_;
}

void BundleDatabase::AddAsset(const AssetKey*, IoFile*, uintptr_t)
{
}

void BundleDatabase::RemoveAsset(const AssetKey*)
{
}

void BundleDatabase::AddIfMissing(const AssetKey*, IoFile*)
{
}

// 0x826B9BC8
bool BundleDatabase::SupportsReaders()
{
    return false;
}

// 0x826B9BC8
AssetFileReader* BundleDatabase::CreateReader(IoFile*, void*, int32_t)
{
    return nullptr;
}

void BundleDatabase::DestroyReader(AssetFileReader*)
{
}

// 0x826B9BC8
AssetDatabaseTask* BundleDatabase::CreateAddTask(const AssetKey*, uintptr_t, uint32_t, IoFile**)
{
    return nullptr;
}

void BundleDatabase::DestroyAddTask(AssetDatabaseTask*)
{
}

// 0x826B9BC8
AssetDatabaseTask* BundleDatabase::CreateRemoveTask(const AssetKey*, IoFile**)
{
    return nullptr;
}

void BundleDatabase::DestroyRemoveTask(AssetDatabaseTask*)
{
}

// 0x822904E0. The context is the one BundleDatabase_Poll allocated for the dependency.
void BundleDependency_OnLoaded(IoResult* result, void* userData)
{
    auto* context = static_cast<AssetRequestData*>(userData);
    if (result->status == kIoSuccess)
        ++context->parent->dependenciesLoaded;
    Mem_Free(context);
}

// 0x82290A88. Activates the loaded bundles it depends on, except banjox_common, then requests every asset.
void BundleDatabase_Activate(AssetDatabase* database)
{
    auto* bundle = static_cast<BundleDatabase*>(database);
    const BundleHeader* header = bundle->header;
    if (!bundle->assets)
    {
        const uint32_t size = sizeof(void*) * header->entryCount;
        bundle->assets = static_cast<void**>(Mem_Alloc(size));
        std::memset(bundle->assets, 0, size);
    }

    static const AssetId kCommonBundle = AssetId_FromName("aid_bundle_banjox_common", 0);
    const AssetId* dependencies = DependenciesOf(header);
    for (uint32_t i = 0; i < header->dependencyCount; ++i)
    {
        const AssetId* dependency = &dependencies[i];
        if (AssetId_GetType(*dependency) != AssetType_Bundle || Movie_SameAsset(&kCommonBundle, dependency))
            continue;
        for (int slot = 0; slot < kBundleSlotCount; ++slot)
        {
            if (Movie_SameAsset(dependency, &g_bundleSlots[slot]))
                BundleDatabase_Activate(FileManager_FindDatabase(g_fileManager, static_cast<uint8_t>(slot)));
        }
    }

    const BundleEntry* bundleEntries = EntriesOf(header);
    for (uint32_t i = 0; i < header->entryCount; ++i)
        Asset_Request(&bundleEntries[i].id, &bundle->assets[i], 4, nullptr, 0, nullptr, nullptr);
}

// 0x822901F0. The assets array keeps its stale handles.
void BundleDatabase_Deactivate(AssetDatabase* database)
{
    auto* bundle = static_cast<BundleDatabase*>(database);
    if (bundle->assets)
    {
        for (uint32_t i = 0; i < bundle->header->entryCount; ++i)
        {
            if (bundle->assets[i])
            {
                Asset_Release(bundle->assets[i]);
                LoadingScreen_KeepAlive();
            }
        }
    }
    const AssetId* dependencies = DependenciesOf(bundle->header);
    for (uint32_t i = 0; i < bundle->header->dependencyCount; ++i)
        BundleDatabase_DeactivateById(&dependencies[i]);
}

// 0x8228BD58. Banjox_common and ids that aren't bundles are left alone.
void BundleDatabase_DeactivateById(const AssetId* id)
{
    static const AssetId kCommonBundle = AssetId_FromName("aid_bundle_banjox_common", 0);
    if (AssetId_GetType(*id) != AssetType_Bundle || Movie_SameAsset(&kCommonBundle, id))
        return;
    for (int slot = 0; slot < kBundleSlotCount; ++slot)
    {
        if (!Movie_SameAsset(id, &g_bundleSlots[slot]))
            continue;
        if (AssetDatabase* database = FileManager_FindDatabase(g_fileManager, static_cast<uint8_t>(slot)))
            BundleDatabase_Deactivate(database);
    }
}

// 0x822903D8. Drops the streamed texture mips of the bundle's loaded models, each model once until it's
// reacquired; with deep, those of the bundles it depends on too, but not theirs.
void BundleDatabase_DropMips(AssetDatabase* database, bool deep)
{
    auto* bundle = static_cast<BundleDatabase*>(database);
    if (bundle->assets)
    {
        const BundleEntry* bundleEntries = EntriesOf(bundle->header);
        for (uint32_t i = 0; i < bundle->header->entryCount; ++i)
        {
            auto* const model = static_cast<ModelAsset*>(bundle->assets[i]);
            if (!model || AssetId_GetType(bundleEntries[i].id) != AssetType_Model)
                continue;
            if (!g_modelsWithoutMips.count(model))
            {
                ModelAsset_DropMips(model);
                g_modelsWithoutMips.insert(model);
            }
            LoadingScreen_KeepAlive();
        }
    }
    if (deep)
    {
        const AssetId* dependencies = DependenciesOf(bundle->header);
        for (uint32_t i = 0; i < bundle->header->dependencyCount; ++i)
            BundleDatabase_DropMipsById(&dependencies[i], false);
    }
}

// 0x822902A0. Gets back the texture mips BundleDatabase_DropMips dropped; with deep, for the bundles it depends on too.
void BundleDatabase_RestoreMips(AssetDatabase* database, bool deep)
{
    auto* bundle = static_cast<BundleDatabase*>(database);
    if (bundle->assets)
    {
        const BundleEntry* bundleEntries = EntriesOf(bundle->header);
        for (uint32_t i = 0; i < bundle->header->entryCount; ++i)
        {
            auto* const model = static_cast<ModelAsset*>(bundle->assets[i]);
            if (!model || AssetId_GetType(bundleEntries[i].id) != AssetType_Model)
                continue;
            if (g_modelsWithoutMips.find(model) != g_modelsWithoutMips.end())
            {
                ModelAsset_RestoreMips(model);
                g_modelsWithoutMips.erase(model);
            }
            LoadingScreen_KeepAlive();
        }
    }
    if (deep)
    {
        const AssetId* dependencies = DependenciesOf(bundle->header);
        for (uint32_t i = 0; i < bundle->header->dependencyCount; ++i)
            BundleDatabase_RestoreMipsById(&dependencies[i], false);
    }
}

// 0x8228C158. Ids that aren't bundles are left alone.
void BundleDatabase_RestoreMipsById(const AssetId* id, bool deep)
{
    if (AssetId_GetType(*id) != AssetType_Bundle)
        return;
    for (int slot = 0; slot < kBundleSlotCount; ++slot)
    {
        if (Movie_SameAsset(id, &g_bundleSlots[slot]))
            BundleDatabase_RestoreMips(FileManager_FindDatabase(g_fileManager, static_cast<uint8_t>(slot)), deep);
    }
}

// 0x8228C1E8. Ids that aren't bundles are left alone.
void BundleDatabase_DropMipsById(const AssetId* id, bool deep)
{
    if (AssetId_GetType(*id) != AssetType_Bundle)
        return;
    for (int slot = 0; slot < kBundleSlotCount; ++slot)
    {
        if (Movie_SameAsset(id, &g_bundleSlots[slot]))
            BundleDatabase_DropMips(FileManager_FindDatabase(g_fileManager, static_cast<uint8_t>(slot)), deep);
    }
}

// 0x822915A0
BundleAssetState::~BundleAssetState()
{
    delete key;
}

// 0x82291620
void BundleAssetState::ReleaseData()
{
    --database->liveAssets;
}

// 0x826C21E8
uint32_t BundleAssetState::Size()
{
    return sizeof(BundleAssetState);
}

// 0x82299328
void BundleAssetState::CloseFile()
{
    delete file;
}

// 0x822942D0
uint32_t BundleAssetLoader::Start(int32_t, void*)
{
    ++static_cast<BundleDatabase*>(database)->liveAssets;
    return kIoSuccess;
}

// 0x82294300. The asset is the file's symbol in the bundle's Caff; a miss gives back the count Start took.
uint32_t BundleAssetLoader::Poll(FileManager*, IoResult* out)
{
    auto* bundle = static_cast<BundleDatabase*>(database);
    const uint32_t symbol = static_cast<EntryFile*>(file)->entry;
    if (Caff* bundleCaff = bundle->caff)
    {
        void* address = nullptr;
        Caff_SymbolAddress(bundleCaff, symbol, &address);
        if (address)
        {
            out->buffer.store(address, std::memory_order_release);
            CaffSymbolInfo info;
            Caff_SymbolInfo(bundleCaff, symbol, &info);
            out->size.store(info.size, std::memory_order_release);
            out->gpuSize.store(0, std::memory_order_release);
            out->status.store(kIoSuccess, std::memory_order_release);
            return kIoSuccess;
        }
        out->status.store(kErrorFileNotFound, std::memory_order_release);
    }
    --bundle->liveAssets;
    return kErrorFileNotFound;
}

// 0x822943E0
AssetState* BundleAssetLoader::CreateState(const AssetKey* key, uintptr_t allocHint, void* memory)
{
    if (!memory)
        return nullptr;
    return new (memory) BundleAssetState(static_cast<BundleDatabase*>(database), key->Clone(allocHint));
}

// 0x826C21E8
uint32_t BundleAssetLoader::StateSize()
{
    return sizeof(BundleAssetState);
}

void BundleAssetLoader::vf5()
{
}

// 0x82294858
StreamBundleDatabase::StreamBundleDatabase(const char* directory_, IoFile* file_, uint8_t id_, uint32_t deviceIndex_,
                                           uint32_t sortKey_, int32_t priority_, AsyncCore* core_,
                                           BundleOwner* owner_)
    : file(file_), event(CreateEventW(nullptr, 1, 0, nullptr)), owner(owner_)
{
    id = id_;
    sortKey = sortKey_;
    priority = priority_;
    core = core_;
    deviceIndex = deviceIndex_;
    String_CopyTruncated(directory, sizeof(directory), directory_);
}

// 0x822949B8. As with BundleDatabase, the event is never closed.
StreamBundleDatabase::~StreamBundleDatabase()
{
}

// 0x82294A20
AssetDatabase* StreamBundleDatabase::Clone()
{
    return new StreamBundleDatabase(directory, file, id, deviceIndex, sortKey, priority, core, owner);
}

// 0x82294A88. Opens the file and reads its 20-byte header; Poll then reads the table.
uint32_t StreamBundleDatabase::Start()
{
    context = {};
    uint32_t status = AsyncCore_PostOpen(core, file, priority, nullptr, &context, &openResult);
    if (!status)
        status = AsyncCore_PostRead(core, file, 0, 0, sizeof(StreamBundleHeader), nullptr,
                                    reinterpret_cast<void**>(&header), nullptr, priority, nullptr, &context,
                                    &readResult);
    IoThread_Kick();
    if (!status)
        return kIoPending;
    if (status != kIoPending && status != kIoIncomplete)
        SetEvent(event);
    return status;
}

// 0x82294B48. The buffers were read with owner 0 but go back through deviceIndex.
void StreamBundleDatabase::Stop()
{
    if (header)
    {
        for (uint32_t i = 0; i < header->dependencyCount; ++i)
        {
            if (table[i])
                BundleSlots_Release(&table[i]);
        }
        AsyncCore_ReleaseBuffer(core, header, deviceIndex);
        header = nullptr;
    }
    if (table)
    {
        AsyncCore_ReleaseBuffer(core, table, deviceIndex);
        table = nullptr;
    }
    AsyncCore_PostClose(core, file, priority, nullptr, &context, nullptr);
    IoThread_Kick();
    if (file)
        AsyncCore_CloseFile(core, file);
}

// 0x82294C18. Reads the table after the header, checks the version, then mounts each dependency.
// Unlike BundleDatabase it doesn't wait for them: the event is set as soon as they are posted.
uint32_t StreamBundleDatabase::Poll(FileManager* manager)
{
    uint32_t status = readResult->status;
    if (status == kIoPending || status == kIoIncomplete)
        return status;

    if (!tableRequested && !status)
    {
        FreeResult(readResult);
        readResult = nullptr;
        AsyncCore_PostRead(core, file, 0, sizeof(StreamBundleHeader),
                           header->entryCount * header->entrySize + sizeof(AssetId) * header->dependencyCount,
                           nullptr, reinterpret_cast<void**>(&table), nullptr, priority, nullptr, &context,
                           &readResult);
        tableRequested = 1;
        return kIoPending;
    }

    // A failed read reports the open's status, even when that is 0.
    if (status)
        status = openResult->status;
    else if (!IsLoadableVersion(header->version, "streambundle", kStreamOldMin, kStreamOldMax))
        status = kErrorBadFormat;
    FreeResult(openResult);
    FreeResult(readResult);
    if (status == kIoPending || status == kIoIncomplete)
        return status;

    if (!status)
    {
        tableEntries = reinterpret_cast<StreamBundleEntry*>(table + header->dependencyCount);
        for (uint32_t i = 0; i < header->entryCount; ++i)
            entries.insert({tableEntries[i].id, &tableEntries[i]});

        for (uint32_t i = 0; i < header->dependencyCount; ++i)
        {
            uint8_t slot = 0xFF;
            char path[kIoPathSize];
            AssetBundle_BuildPath(path, table[i]);
            if (!BundleSlots_Acquire(owner, &table[i], &slot, true))
                continue;

            AssetRequestData dependencyContext = {}; // only the file factory sees it, which ignores it
            IoFileDesc desc;
            desc.bufferOwner = 1;
            desc.path = path;
            IoFile* dependencyFile =
                AsyncCore_OpenFile(g_asyncCore, desc, reinterpret_cast<uintptr_t>(&dependencyContext));
            auto* dependency =
                new StreamBundleDatabase(kBundleDirectory, dependencyFile, slot, 0, 0, 2, g_asyncCore, owner);
            PostDependency(manager, dependency, nullptr, nullptr);
        }
    }
    SetEvent(event);
    return status;
}

// Inlined at every use: a zero wait on the manual-reset event.
bool StreamBundleDatabase::IsLoaded() const
{
    return WaitForSingleObject(event, 0) == kWaitObject0;
}

// 0x822950C0. Unlike BundleDatabase it never waits; a debug-directory file is replaced only by a newer revision.
void StreamBundleDatabase::Resolve(const AssetKey* key, IoFile* currentFile, AssetDatabase* currentDatabase,
                                   IoFile** outFile, AssetDatabase** outDatabase, uintptr_t)
{
    if (!IsLoaded() ||
        (currentDatabase && (currentDatabase->id == kAssetDatabaseDlc || currentDatabase->id == kAssetDatabaseUpdate)))
    {
        *outDatabase = currentDatabase;
        *outFile = currentFile;
        return;
    }

    auto it = entries.end();
    if (!currentFile || !currentDatabase ||
        (currentFile->revision < header->revision && currentDatabase->id == kAssetDatabaseDebug))
        it = entries.find(key->id);
    if (it == entries.end())
    {
        *outFile = currentFile;
        *outDatabase = currentDatabase;
        return;
    }

    const StreamBundleEntry* entry = it->second;
    if (currentDatabase)
        currentDatabase->ReleaseFile(currentFile);

    IoFileDesc desc;
    desc.bufferOwner = 1;
    desc.path = file->path;
    desc.baseOffset = file->baseOffset + entry->offset;
    desc.sortKey = file->sortKey;
    desc.revision = header->revision;
    auto* resolved = new EntryFile(desc);
    resolved->entry = entry->size;
    resolved->assetId = entry->id;
    *outFile = resolved;
    *outDatabase = this;
}

void StreamBundleDatabase::vf6()
{
}

void StreamBundleDatabase::vf7()
{
}

// 0x822953A8. Lists nothing until Poll has finished.
uint32_t StreamBundleDatabase::CollectMatching(const AssetNameFilter* filter, AssetIdList** list)
{
    if (!IsLoaded())
        return kIoSuccess;
    AssetIdList* const out = *list;
    for (uint32_t i = 0; i < header->entryCount; ++i)
    {
        const AssetId* entryId = &tableEntries[i].id;
        if (!filter->count || AssetNameFilter_Matches(AssetNames_Find(entryId), filter->count, filter->tokens))
            AssetIdList_Add(out, entryId);
    }
    return kIoSuccess;
}

// 0x82295458
uint32_t StreamBundleDatabase::CollectByType(uint32_t type, AssetIdList** list)
{
    if (!IsLoaded())
        return kIoSuccess;
    AssetIdList* const out = *list;
    for (uint32_t i = 0; i < header->entryCount; ++i)
    {
        if (AssetId_GetType(tableEntries[i].id) == type)
            AssetIdList_Add(out, &tableEntries[i].id);
    }
    return kIoSuccess;
}

// 0x822954F8
bool StreamBundleDatabase::Contains(const AssetKey* key)
{
    if (!IsLoaded())
        return false;
    return entries.count(key->id) != 0;
}

// 0x822952E8. The loader reads the entry's range of the open stream file; the resolved file is done with.
AssetLoader* StreamBundleDatabase::CreateLoader(IoFile* resolved)
{
    auto* loader = new StreamedAssetLoader;
    loader->database = this;
    loader->file = file;
    loader->core = core;
    loader->bufferOwner = static_cast<int32_t>(deviceIndex);
    loader->offset = resolved->baseOffset;
    loader->readSize = static_cast<EntryFile*>(resolved)->entry;
    delete resolved;
    return loader;
}

// 0x82297AD0
void StreamBundleDatabase::DestroyLoader(AssetLoader* loader)
{
    delete loader;
}

// 0x82295590. The stream file itself stays open until Stop.
void StreamBundleDatabase::ReleaseFile(IoFile* file_)
{
    if (file_ != file)
        delete file_;
}

void StreamBundleDatabase::AddAsset(const AssetKey*, IoFile*, uintptr_t)
{
}

void StreamBundleDatabase::RemoveAsset(const AssetKey*)
{
}

void StreamBundleDatabase::AddIfMissing(const AssetKey*, IoFile*)
{
}

// 0x826B9BD0
bool StreamBundleDatabase::SupportsReaders()
{
    return true;
}

// 0x822955C8. A priority of -1 uses the database's own.
AssetFileReader* StreamBundleDatabase::CreateReader(IoFile* file_, void*, int32_t priority_)
{
    return new StreamBundleReader(this, file_, priority_ == -1 ? priority : priority_, file);
}

// 0x82295678
void StreamBundleDatabase::DestroyReader(AssetFileReader* object)
{
    delete object->file;
    delete object;
}

// 0x826B9BC8
AssetDatabaseTask* StreamBundleDatabase::CreateAddTask(const AssetKey*, uintptr_t, uint32_t, IoFile**)
{
    return nullptr;
}

void StreamBundleDatabase::DestroyAddTask(AssetDatabaseTask*)
{
}

// 0x826B9BC8
AssetDatabaseTask* StreamBundleDatabase::CreateRemoveTask(const AssetKey*, IoFile**)
{
    return nullptr;
}

void StreamBundleDatabase::DestroyRemoveTask(AssetDatabaseTask*)
{
}

// 0x82296298. Nothing to open: the stream file already is, so the callback runs at once with a zeroed result.
void StreamBundleReader::Open(IoCallback callback, void* userData)
{
    if (!opened)
        opened = 1;
    IoResult result = {};
    callback(&result, userData);
}

// 0x821B2580. Wave banks and movies are read straight into the caller's buffer, without a buffer owner.
void StreamBundleReader::Read(uint32_t offset, uint32_t size, void* buffer, void** outBuffer, uint32_t* outSize,
                              IoCallback callback, void* userData)
{
    if (!opened)
        return;
    const uint32_t type = AssetId_GetType(static_cast<EntryFile*>(file)->assetId);
    const int32_t owner = (type == AssetType_XWaveBank || type == AssetType_Xmv) ? 0 : 1;
    AsyncCore_PostRead(g_asyncCore, streamFile, owner, file->baseOffset + offset, size, buffer, outBuffer, outSize,
                       priority, callback, userData, nullptr);
}

// 0x82296318
void StreamBundleReader::Close(IoCallback callback, void* userData)
{
    if (opened)
        opened = 0;
    IoResult result = {};
    callback(&result, userData);
}

// 0x82296398
uint32_t StreamBundleReader::FileSize()
{
    return opened ? static_cast<EntryFile*>(file)->entry : 0;
}
