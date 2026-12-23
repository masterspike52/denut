#pragma once

#include <cstdint>

struct App;

extern int32_t g_backgroundSkipsColourClear; // one of the conditions for Game_RenderFrame's 48 or 63
extern int32_t g_keepAliveBlockCount;
extern int32_t g_isKeepAliveRunning; // set while LoadingScreen_KeepAlive runs
extern int32_t g_loadingScreenReady; // 0x82E18114
extern volatile int32_t g_mainThreadOwnsDevice; // polled by the present-forever loop
extern uint8_t g_discReadFailed; // when set, the keep-alive only presents, forever
extern int32_t g_klungoPongScenes;
extern App* g_app;
extern uint8_t g_isUpdatingUi; // guards LoadingScreen_PumpUi against reentry
extern int32_t g_isStartingTransition;
extern uint8_t g_isUpdatingTransitions;

// 0x8220B5E8. Runs a loading-screen frame at most every 33 ms while the main thread waits on a load.
void LoadingScreen_KeepAlive();
bool LoadingScreen_ShouldPump(); // 0x822846C8
