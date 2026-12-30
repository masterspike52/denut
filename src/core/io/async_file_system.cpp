#include "core/io/async_file_system.h"

#include "core/async_load.h"
#include "core/game_callbacks.h"
#include "core/io/async_core.h"
#include "core/io/bundle_reader.h"
#include "core/io/file_manager.h"
#include "core/io/io_device.h"
#include "core/io/io_file.h"
#include "core/io/io_queue.h"
#include "core/jobs.h"
#include "core/memory.h"
#include "core/string_util.h"
#include "core/thread_context.h"
#include "core/thread_registry.h"
#include "libraries/xam.h"

char g_gameRootPath[kGameRootPathSize];
void* g_ioJobTakenEvent; // 0x82DF0B1C

namespace
{
constexpr int kIoThreadSlot = 1;
constexpr uint32_t kIoThreadProcessor = 4;
constexpr int kCaffBufferOwner = 1;
constexpr uint32_t kDvdDeviceUnk0C = 16;
constexpr int32_t kReadAllPriority = 2;

char s_unlistedError[16]; // 0x82E2B750

// 0x82D9B320, ended by a 0. Each entry in the game also has the code's name and description, which nothing reads.
constexpr uint32_t kListedErrors[] = {112, 183, 82,  2,    3,    15,   87,   1784, 8,   14,   23,   13,
                                      18,  995, 6,   123,  206,  32,   29,   30,   38,  267,  4336, 1392,
                                      1237, 1359, 170, 1169, 1629, 1306, 110, 1246, 997, 0};

// Inlined into IoThread_Loop: one pass over the file manager and the async core.
// Returns non-zero while anything is still in flight.
uint32_t PumpFileManager()
{
    FileManager* manager = g_fileManager;
    uint32_t busy = 0;
    if (manager->mounting)
    {
        busy = 1;
        manager->requestsHeldBack = 1;
    }
    else
    {
        manager->requestsHeldBack = 0;
        void* item = nullptr;
        manager->requests->Pop(&item);
        while (item)
        {
            ++busy;
            auto* request = static_cast<FileRequest*>(item);
            request->Begin(manager);
            manager->active.push_back(request);
            if (manager->mounting == 1)
                break;
            manager->requests->Pop(&item);
        }
    }
    busy += FileManager_ProcessPending(manager);
    busy += FileStreamer_Pump(&manager->streamer, manager);
    busy += FileManager_ProcessRetired(manager);

    AsyncCore* core = g_asyncCore;
    uint32_t transfers = AsyncCore_ProcessCommands(core);
    transfers |= AsyncCore_StartTransfers(core);
    transfers |= AsyncCore_PollTransfers(core);
    AsyncCore_Cleanup(core);
    Sleep(0);
    return transfers + busy;
}

void IoThreadStartCallback(intptr_t)
{
    IoThread_Start();
}

void IoThreadLoopCallback(intptr_t arg)
{
    IoThread_Loop(arg);
}
} // namespace

// 0x822F64F8
void AsyncFileSystem_Init()
{
    String_CopyTruncated(g_gameRootPath, sizeof(g_gameRootPath), "GAME:\\");

    LockFreeIoQueue queuePrototype(nullptr);

    g_ioFileFactory = new IoFileFactory;

    XFileCacheParams cache = {};
    cache.unk0C = 4;
    cache.unk14 = 0x20000;
    cache.unk18 = 32;
    cache.unk1C = 128;
    cache.unk20 = 0x40000;
    XFileCacheInit(&cache);

    g_asyncCore = new AsyncCore(&queuePrototype);
    AsyncCore_PostCreateChannel();

    BundleReader readerPrototype;
    g_asyncCore->bufferOwners[kCaffBufferOwner] = readerPrototype.Clone();

    DvdDevice devicePrototype("", kDvdDeviceUnk0C);
    AsyncCore_PostMountDevice(&devicePrototype);

    g_gameCallbacks[kCallbackThreadStart + kIoThreadSlot] = IoThreadStartCallback;
    g_gameCallbacks[kCallbackThreadLoop + kIoThreadSlot] = IoThreadLoopCallback;

    g_ioJobTakenEvent = CreateEventW(nullptr, 0, 1, nullptr);
}

// 0x822F6928. Clears the same per-thread fields as ThreadContext_Reset, then moves to core 4.
void IoThread_Start()
{
    ThreadContext_Reset();
    XSetThreadProcessor(g_threadRegistry.records[kIoThreadSlot].handle, kIoThreadProcessor);
}

// 0x822F6988. The I/O thread's job loop; a pump job runs the file manager until it goes idle.
void IoThread_Loop(intptr_t)
{
    JobMessage* message = nullptr;
    ThreadRegistry_GetSlot(GetCurrentThreadId());

    bool empty;
    do
    {
        if (message)
            Mem_Free(message);

        message = Job_PopForCurrentThread();
        SetEvent(g_ioJobTakenEvent);
        if (message)
        {
            if (message->type == kJobCompressReplayChunk || message->type == kJobAsyncLoad2)
                ReplayChunk_HandleJob(message);
            else if (message->type == kJobPumpFileManager)
                while (PumpFileManager())
                {
                }
            else
                Job_Execute(message);
        }

        XLockFreeQueue* queue = g_jobQueues[ThreadRegistry_GetSlot(GetCurrentThreadId())];
        empty = queue ? XLockFreeQueueIsEmpty(queue) != 0 : true;
    } while (!empty);

    if (message)
        Mem_Free(message);
}

// 0x8222D4B0. The event is set again each time the I/O thread takes a job, so at most one pump job is queued.
void IoThread_Kick()
{
    if (WaitForSingleObject(g_ioJobTakenEvent, 0) != kWaitObject0)
        return;
    Job_Post(kJobPumpFileManager, kIoThreadSlot);
}

// 0x822F5AE0. Returns the code as it is; one that isn't listed is also formatted into a buffer nothing reads.
uint32_t IoError_Report(uint32_t status)
{
    if (status == 0 || status == 996 || status == 997 || status == 1246)
        return status;
    for (const uint32_t* code = kListedErrors; *code; ++code)
    {
        if (*code == status)
            return status;
    }
    String_Printf(s_unlistedError, sizeof(s_unlistedError), "%d", status);
    return status;
}

// 0x822F6B70
uint32_t File_ReadAll(IoFile* file, void** outBuffer, uint32_t* outSize, IoCallback callback, void* userData,
                      IoResult** outOpen, IoResult** outRead, IoResult** outClose)
{
    uint32_t status = AsyncCore_PostOpen(g_asyncCore, file, kReadAllPriority, nullptr, userData, outOpen);
    if (!status)
    {
        status = AsyncCore_PostRead(g_asyncCore, file, file->bufferOwner, 0, 0, nullptr, outBuffer, outSize,
                                    kReadAllPriority, callback, userData, outRead);
        if (!status)
            status = AsyncCore_PostClose(g_asyncCore, file, kReadAllPriority, nullptr, userData, outClose);
    }
    IoThread_Kick();
    return IoError_Report(status);
}
