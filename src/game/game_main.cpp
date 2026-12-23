#include "game/game_main.h"

#include "core/frame_timer.h"
#include "core/game_callbacks.h"
#include "core/jobs.h"
#include "core/memory.h"
#include "core/notify.h"
#include "core/thread_registry.h"
#include "core/vector_constants.h"
#include "game/audio.h"
#include "game/camera.h"
#include "game/game_init.h"
#include "game/game_update.h"
#include "game/input.h"
#include "game/model_instance.h"
#include "game/render_frame.h"
#include "game/save_queue.h"
#include "game/ui.h"
#include "game/worlds.h"
#include "libraries/xam.h"

int32_t g_startupPhase;
uint32_t g_frameCount;
uint32_t g_framesSinceWorldDestroy; // 0x82DE89F4
float g_rawElapsedTime;             // 0x82DE89F8
DelayedCall g_delayedCalls[kDelayedCallCount];
InlineArray g_delayedReleases;
int32_t g_frameCountdownEnabled;
int32_t g_frameCountdown;

namespace
{
constexpr uint32_t kJobWorkerCount = 5;
constexpr uint32_t kQueueWaits = 8; // XLockFreeRemoveFromQueue waits for an entry

XThreadNotification s_vectorConstantsNotify; // 0x82DE8210

// 0x823ADDE0
void* JobQueue_AllocateBlock(void*, uint32_t size)
{
    return Mem_Alloc(size);
}

// 0x8251B4D8
void JobQueue_FreeBlock(void*, void* block)
{
    Mem_Free(block);
}
} // namespace

// 0x821CB068
int GameMain()
{
    s_vectorConstantsNotify.routine = VectorConstants_OnThreadNotify;
    XRegisterThreadNotifyRoutine(&s_vectorConstantsNotify, 1);
    VectorConstants_OnThreadNotify(1);

    for (XLockFreeQueue*& queue : g_jobQueues)
    {
        XLockFreeCreateParams params = {};
        params.allocate = JobQueue_AllocateBlock;
        params.free = JobQueue_FreeBlock;
        params.structureSize = sizeof(uint32_t) * 13;
        params.unk10 = -1;
        params.flags |= kQueueWaits;
        XLockFreeCreate(&params, &queue);
    }
    g_jobQueuesCreated = true;

    // Worker n runs on hardware thread n and owns registry record n.
    for (uint32_t processor = 1; processor <= kJobWorkerCount; ++processor)
    {
        ThreadRecord& record = g_threadRegistry.records[processor];
        record.handle = CreateThread(nullptr, 0, JobWorkerThread, reinterpret_cast<void*>(uintptr_t(processor)),
                                     kCreateSuspended, &record.threadId);
        record.slot = static_cast<int32_t>(processor);
        if (record.handle)
        {
            XSetThreadProcessor(record.handle, processor);
            ResumeThread(record.handle);
        }
    }

    QueryPerformanceCounter(&g_bootTimestamp);
    QueryPerformanceFrequency(&g_frameTimer);
    g_startupPhase = 0;

    Game_Init();

    bool running;
    do
    {
        running = Game_Tick();
        Game_RenderFrame();
        if (g_frameCountdownEnabled && g_frameCountdown > 0)
            --g_frameCountdown;
    } while (running);

    return 0;
}

// 0x821DE810
bool Game_Tick()
{
    Frame_UpdateTimer();

    g_rawElapsedTime += g_rawFrameTime;
    ++g_framesSinceWorldDestroy;
    ++g_frameCount;

    for (DelayedCall& call : g_delayedCalls)
    {
        if (call.framesLeft && --call.framesLeft == 0)
        {
            call.fn(call.arg);
            call.arg = 0;
            call.fn = nullptr;
        }
    }

    Game_ProcessPendingReset(0);
    Input_Update();
    Audio_Update();
    SaveQueue_Update();

    // Finds the lowest heap id that heaps 1-4 don't use; the shipped build discards the result.
    RecursiveLock_Enter(&g_memory.lock, 1, GetCurrentThreadId() + 1);
    for (uint32_t id = 1; id != 0; ++id)
    {
        bool used = false;
        for (int32_t i = 1; i < kHeapCount; ++i)
        {
            if (g_memory.heaps[i].id == id)
            {
                used = true;
                break;
            }
        }
        if (!used)
            break;
    }
    RecursiveLock_Leave(&g_memory.lock);

    Notifications_Dispatch();
    Hooks_Call(15, 0);
    Game_Update();
    UI_Update();

    for (uint32_t i = 0; i < g_delayedReleases.count; ++i)
    {
        auto* entry = reinterpret_cast<DelayedRelease*>(g_delayedReleases.data + g_delayedReleases.elementSize * i);
        if (--entry->framesLeft <= 0)
        {
            DelayedRelease_Free(entry->object);
            InlineArray_Remove(&g_delayedReleases, entry);
            --i;
        }
    }

    Levels_Update();
    return true;
}
