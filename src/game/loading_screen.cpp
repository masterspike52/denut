#include "game/loading_screen.h"

#include <algorithm>

#include "core/notify.h"
#include "game/app.h"
#include "game/audio.h"
#include "game/font_renderer.h"
#include "game/game_main.h"
#include "game/game_mode.h"
#include "game/multiplayer.h"
#include "game/profiles.h"
#include "game/saving_icon.h"
#include "game/transitions.h"
#include "libraries/d3d.h"
#include "libraries/font_cache.h"
#include "libraries/xam.h"

int32_t g_backgroundSkipsColourClear; // 0x82E180D4
int32_t g_keepAliveBlockCount;        // 0x82E180E8
int32_t g_isKeepAliveRunning;         // 0x82E180EC
int32_t g_loadingScreenReady;
volatile int32_t g_mainThreadOwnsDevice; // 0x82E18118
uint8_t g_discReadFailed;                // 0x82E1823A
int32_t g_klungoPongScenes;              // 0x82E19A38
App* g_app;                              // 0x82E19A60
uint8_t g_isUpdatingUi;                  // 0x82E19AB8
int32_t g_isStartingTransition;          // 0x82E19FA4
uint8_t g_isUpdatingTransitions;         // 0x82E19FBC

namespace
{
constexpr uint32_t kKeepAliveIntervalMs = 33;
constexpr float kMaxFrameTime = 0.2f;

// The resolve and swap that end each loading-screen frame, on the D3D device's front buffer.
void PresentFrontBuffer()
{
    D3DDevice_Resolve(g_device, 0, nullptr, g_frontBuffers[g_frontBufferIndex], nullptr, 0, 0, nullptr, 1.0f,
                      0, nullptr);
    Display_SetShaderGprPreset(0);
    D3DDevice_SynchronizeToPresentationInterval(g_device, 0);
    D3DDevice_Swap(g_device, g_frontBuffers[g_frontBufferIndex], nullptr);
    Display_SetShaderGprPreset(7);
}
} // namespace

// 0x822846C8
bool LoadingScreen_ShouldPump()
{
    if (g_discReadFailed)
        return true;
    if (g_pendingUnloads + g_pendingLoads > 0)
        return Game_IsLoading();
    return g_transitionIsLoading || g_frameCountdown > 0;
}

// 0x8220B5E8
void LoadingScreen_KeepAlive()
{
    if (g_isKeepAliveRunning)
        return;
    g_isKeepAliveRunning = 1;

    if (g_discReadFailed)
    {
        for (;;)
        {
            while (!g_mainThreadOwnsDevice)
            {
            }
            D3DDevice_Swap(g_device, g_frontBuffers[g_frontBufferIndex], nullptr);
        }
    }

    if (LoadingScreen_ShouldPump() && !g_isStartingTransition && !g_isUpdatingTransitions && !g_isLoadingPumping && !g_keepAliveBlockCount)
    {
        const uint32_t now = GetTickCount();
        const uint32_t elapsed = now - static_cast<uint32_t>(g_lastLoadingPumpTime);
        if (elapsed >= kKeepAliveIntervalMs)
        {
            g_isLoadingPumping = 1;
            Notifications_Dispatch();
            SavingIcon_Update();
            MultiplayerLeave_Pump();
            Audio_Update();
            Profiles_PollSignIns();
            if (void* fontCache = UISystem_Get()->fontCache)
                FontCache_Update(fontCache);

            if (g_loadingScreenReady)
            {
                const float frameTime = std::min(static_cast<float>(elapsed) * 0.001f, kMaxFrameTime);
                Display_BeginFrame(63);
                if (!g_isUpdatingUi)
                {
                    g_isUpdatingUi = 1;
                    if (g_app)
                        LoadingScreen_PumpUi(g_app);
                    g_isUpdatingUi = 0;
                }
                Transitions_Update(frameTime);
                Transitions_Draw();
                Display_ResolveSceneTextures();
                Render_RestoreSceneColourAndDepth();
                if (!g_klungoPongScenes && g_app)
                    App_DrawScenes(g_app, 0, 0);
                PresentFrontBuffer();
                g_lastLoadingPumpTime = static_cast<int32_t>(now);
            }

            SwitchToThread();
            g_isLoadingPumping = 0;
        }
    }

    g_isKeepAliveRunning = 0;
}
