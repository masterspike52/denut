#pragma once

#include <cstdint>

// XAM and XAPI, the Xbox's system libraries: what the game calls of them, not decompiled code.

struct XOverlapped;
struct XSystemTime;

constexpr uint32_t kErrorIoPending = 997; // ERROR_IO_PENDING

// Overlapped calls and enumerators.
uint32_t XGetOverlappedResult(XOverlapped* overlapped, uint32_t* result, bool wait); // 0x826F0738
uint32_t XGetOverlappedResult_826F0620(XOverlapped* overlapped);                     // 0x826F0620
uint32_t XCancelOverlapped(XOverlapped* overlapped);                                 // 0x826F06F8
uint32_t XamEnumerate_thunk(void* handle, void* buffer, uint32_t size, uint32_t* itemsReturned,
                            XOverlapped* overlapped); // 0x826F0720
uint32_t CloseHandle(void* handle);                   // 0x826F0250
void XMsgInProcessCall_wrapper(int32_t unk);          // 0x826F06A8

// The guide's screens.
uint32_t XamShowSigninUI(uint32_t panes, uint32_t flags); // 0x826F0648
uint32_t j_XamShowKeyboardUI(int32_t userIndex, uint32_t flags, const char16_t* defaultText, const char16_t* title,
                             const char16_t* description, char16_t* result, int32_t length,
                             XOverlapped* overlapped); // 0x826F0650
uint32_t XamShowGamerCardUIForXUID_thunk(uint32_t userIndex, uint64_t xuid); // 0x826F0658
uint32_t XamShowAchievementsUI_thunk(uint32_t userIndex);                    // 0x826F0660
uint32_t j_XamShowPlayerReviewUI(uint32_t userIndex, uint64_t xuid);         // 0x826F0668
uint32_t XamShowMarketplaceUI_thunk(int32_t userIndex, int32_t type, uint64_t offerId,
                                    int32_t contentCategories); // 0x826F0670
uint32_t j_XamShowDeviceSelectorUI(int32_t userIndex, int32_t contentType, uint32_t flags, uint64_t bytesRequested,
                                   void* deviceId, XOverlapped* overlapped); // 0x826F0680
[[noreturn]] void XShowDirtyDiscErrorUI(uint32_t userIndex); // 0x826F0688, relaunches the dashboard afterwards

// Users.
uint32_t j_XamUserGetSigninState(uint32_t userIndex);                     // 0x821CB3A8
uint32_t j_XamUserGetName(uint32_t userIndex, char* name, uint32_t size); // 0x826EFE80
uint32_t XUserGetXUID(uint32_t userIndex, uint64_t* xuid);                // 0x826F00C0
uint32_t XamWriteGamerTile_thunk(uint32_t userIndex, uint32_t tile, uint32_t unk,
                                 XOverlapped* overlapped); // 0x826F0020
// The mute list query: 0 on success, with whether the XUID is on the user's list.
uint32_t XMsgInProcessCall_wrapper_82C523B8(uint32_t userIndex, uint64_t xuid, int32_t* onList); // 0x82C523B8
// XUserSetContext, then XUserSetPropertyEx and XUserSetContextEx.
uint32_t SharedVf0_util_826EFDE0(uint32_t userIndex, uint32_t id, uint32_t value); // 0x826EFDE0
uint32_t Presence_util_826EFDE8(uint32_t userIndex, uint32_t id, uint32_t size, const void* value,
                                XOverlapped* overlapped); // 0x826EFDE8
uint32_t Presence_util_826EFD50(uint32_t userIndex, uint32_t id, uint32_t value, XOverlapped* overlapped); // 0x826EFD50
// XUSER_PROFILE_SETTING, 40 bytes; the setting id's top nibble is the data type.
struct XUserProfileSetting
{
    uint32_t source;
    uint32_t unk04;
    uint64_t user;
    uint32_t settingId; // 0x10
    uint32_t unk14;
    uint8_t type; // 0x18
    uint8_t unk19[7];
    union // 0x20
    {
        int32_t i32;
        double f64;
        float f32;
        struct
        {
            uint32_t size;
            const uint32_t* data;
        } binary;
    } value;
};
struct XUserReadProfileSettingResult // the settings follow it
{
    uint32_t count;
    const XUserProfileSetting* settings;
};
uint32_t XUserReadProfileSettings(uint32_t titleId, uint32_t userIndex, uint32_t count, const uint32_t* settingIds,
                                  uint32_t* bufferSize, void* results, XOverlapped* overlapped); // 0x82A03E60

// Achievements.
uint32_t XUserCreateAchievementEnumerator(uint32_t titleId, uint32_t userIndex, uint64_t xuid, uint32_t detailFlags,
                                          uint32_t startingIndex, uint32_t items, uint32_t* bufferSize,
                                          void** handle); // 0x826F0038
uint32_t XUserWriteAchievements(uint32_t count, const void* achievements, XOverlapped* overlapped); // 0x826EFCD0

// Storage devices and content: XDEVICE_DATA, XCONTENT_DATA and XCONTENT_CROSS_TITLE_DATA as the game reads them.
struct XDeviceData
{
    uint32_t deviceId;
    uint32_t deviceType;
    uint64_t totalBytes;
    uint64_t freeBytes;
    wchar_t friendlyName[27];
};
struct XContentData // 308 bytes
{
    uint32_t deviceId;
    uint32_t contentType;
    wchar_t displayName[128];
    char fileName[42];
};
struct XContentCrossTitleData // 312 bytes
{
    XContentData content;
    uint32_t titleId;
};
uint32_t XamContentGetDeviceState(uint32_t deviceId, void* overlapped);     // 0x826F0940
uint32_t j_XamContentGetDeviceData(uint32_t deviceId, XDeviceData* data);   // 0x826F0948
uint32_t XContentCalculateSize(uint64_t size, uint32_t directories);        // 0x826F0950
uint32_t XContentCreate(uint32_t userIndex, const char* rootName, const XContentData* content, uint32_t flags,
                        uint32_t* disposition, uint32_t* licenseMask, XOverlapped* overlapped); // 0x826F09D0
uint32_t j_XamContentClose(const char* rootName, XOverlapped* overlapped);                      // 0x826F0918
uint32_t j_XamContentDelete(uint32_t userIndex, const void* content, XOverlapped* overlapped);  // 0x826F0910
uint32_t XamContentGetThumbnail(uint32_t userIndex, const void* content, void* thumbnail, uint32_t* thumbnailSize,
                                void* overlapped); // 0x826F0930
uint32_t j_XamContentSetThumbnail(uint32_t userIndex, const void* content, const void* thumbnail, uint32_t size,
                                  void* overlapped); // 0x826F0928
uint32_t j_XamContentCreateEnumerator(uint32_t userIndex, uint32_t deviceId, uint32_t contentType, uint32_t flags,
                                      uint32_t items, uint32_t* bufferSize, void** handle); // 0x826F0938
// XContentCreateCrossTitleEnumerator, XEnumerateCrossTitle and XContentCrossTitleCreate.
uint32_t ContentDatabase_vf2_helper_826F0D58(uint32_t userIndex, uint32_t deviceId, uint32_t contentType,
                                           uint32_t flags, uint32_t items, uint32_t* bufferSize,
                                           void** handle); // 0x826F0D58
uint32_t ContentDatabase_vf2_helper_826F1128(void* handle, XContentCrossTitleData* buffer, uint32_t size,
                                           uint32_t* items, XOverlapped* overlapped); // 0x826F1128
uint32_t ContentDatabase_vf2_helper_826F0C10(uint32_t userIndex, const char* rootName,
                                           const XContentCrossTitleData* content, uint32_t disposition,
                                           uint32_t* unk, uint32_t* unk2, uint32_t unk3, uint32_t unk4); // 0x826F0C10

// The guide's own music player.
void XMPOverrideBackgroundMusic(); // 0x82C0B648
void XMPRestoreBackgroundMusic();  // 0x82C0B720

// XAPI's files.
struct XFileOverlapped // OVERLAPPED, 20 bytes
{
    uint32_t status;           // 0x00, 259 (STATUS_PENDING) while the call runs
    uint32_t bytesTransferred; // 0x04
    uint32_t offset;           // 0x08, the file offset
    uint32_t offsetHigh;       // 0x0C
    void* event;               // 0x10, hEvent
};
struct XFindData // WIN32_FIND_DATAA
{
    uint32_t attributes;
    uint64_t creationTime;
    uint64_t lastAccessTime;
    uint64_t lastWriteTime;
    uint32_t sizeHigh;
    uint32_t sizeLow;
    uint32_t reserved[2];
    char fileName[260];
    char alternateName[14];
};
void* CreateFileA(const char* path, uint32_t access, uint32_t shareMode, void* security, uint32_t disposition,
                  uint32_t flags, void* templateFile);                                                  // 0x826F12E0
int32_t ReadFile(void* file, void* buffer, uint32_t size, uint32_t* read, XFileOverlapped* overlapped); // 0x826F1648
int32_t WriteFile(void* file, const void* buffer, uint32_t size, uint32_t* written,
                  XFileOverlapped* overlapped);                                                           // 0x826F1DA8
int32_t GetOverlappedResult(void* file, XFileOverlapped* overlapped, uint32_t* transferred, int32_t wait); // 0x826F1C58
int32_t j_SetLastError_wrapper(void* file, void* overlapped, uint32_t* transferred, int32_t wait); // 0x82274F48
uint32_t SetFilePointer(void* file, int32_t distance, int32_t* distanceHigh, uint32_t method);     // 0x826F14D8
uint32_t GetFileSize(void* file, uint32_t* sizeHigh);  // 0x826F1980
void* FindFirstFileA(const char* path, XFindData* data); // 0x826F1250
int32_t FindNextFileA(void* find, XFindData* data);      // 0x826F17C8
int32_t SetEndOfFile(void* file);                        // 0x826F1D00
int32_t DeleteFileA(const char* path);                   // 0x82C29840
uint32_t GetFileAttributesA(const char* path);           // 0x826F1F50, 0xFFFFFFFF on failure
using XFileReadDone = void (*)(uint32_t error, uint32_t transferred, XFileOverlapped* overlapped);
int32_t ReadFileEx(void* file, void* buffer, uint32_t size, XFileOverlapped* overlapped,
                   XFileReadDone done); // 0x826F19E8, done runs in this thread's next alertable wait
struct XFileCacheParams // 36 bytes
{
    uint32_t unk00[3];
    uint32_t unk0C;
    uint32_t unk10;
    uint32_t unk14;
    uint32_t unk18;
    uint32_t unk1C;
    uint32_t unk20;
};
int32_t XFileCacheInit(const XFileCacheParams* params); // 0x826F1ED0, the cache of the title's files

// Threads.
using XThreadEntry = uint32_t (*)(void* param);
constexpr uint32_t kCreateSuspended = 4;     // CREATE_SUSPENDED
constexpr uint32_t kInfinite = 0xFFFFFFFFu;  // INFINITE
constexpr uint32_t kWaitObject0 = 0;         // WAIT_OBJECT_0
constexpr uint32_t kWaitTimeout = 258;       // WAIT_TIMEOUT
inline void* const kCurrentProcess = reinterpret_cast<void*>(intptr_t{-1}); // GetCurrentProcess
inline void* const kCurrentThread = reinterpret_cast<void*>(intptr_t{-2});  // GetCurrentThread
void* CreateThread(void* attributes, uint32_t stackSize, XThreadEntry entry, void* param, uint32_t flags,
                   uint32_t* threadId);                    // 0x826F0338
int32_t DuplicateHandle(void* sourceProcess, void* source, void* targetProcess, void** target, uint32_t access,
                        int32_t inherit, uint32_t options); // 0x826F41C8
uint32_t GetCurrentThreadId();                             // 0x8220F1E0, inlined almost everywhere
int32_t SetThreadPriority(void* thread, int32_t priority); // 0x826F0348
uint32_t XSetThreadProcessor(void* thread, uint32_t processor); // 0x826F0498
uint32_t ResumeThread(void* thread);                       // 0x826F05E0
int32_t SwitchToThread();                                  // 0x82274A80
void Sleep(uint32_t milliseconds);                         // 0x826F1AB8
uint32_t SleepEx(uint32_t milliseconds, int32_t alertable); // 0x826F1A80
struct XThreadNotification // XTHREAD_NOTIFICATION, 12 bytes
{
    XThreadNotification* next;
    XThreadNotification* previous;
    void (*routine)(int32_t isCreated); // runs on each thread as it starts and ends
};
void XRegisterThreadNotifyRoutine(XThreadNotification* notification, int32_t add); // 0x826F0178

// Memory: the heap calls are the kernel's own, which HeapAlloc and its like stand for.
void* HeapCreate(uint32_t options, uint32_t initialSize, uint32_t maximumSize);  // 0x826F2060
void* RtlAllocateHeap(void* heap, uint32_t flags, uint32_t size);                // 0x8220E3B0
void* HeapReAlloc(void* heap, uint32_t flags, void* block, uint32_t size);       // 0x826F3388
int32_t RtlFreeHeap(void* heap, uint32_t flags, void* block);                    // 0x8220EC78
uint32_t RtlSizeHeap(void* heap, uint32_t flags, const void* block);             // 0x8220F138
void* XPhysicalAlloc(uint32_t size, uint32_t physicalAddress, uint32_t alignment, uint32_t protect); // 0x826F1FB8
void XPhysicalFree(void* block);                                                 // 0x826F2048
uint32_t j_MmQueryAllocationSize(void* block); // 0x826F2040, XPhysicalSize: the size of a physical block
void* VirtualAlloc(void* address, uint32_t size, uint32_t type, uint32_t protect); // 0x826F07D0
int32_t VirtualFree(void* address, uint32_t size, uint32_t type);                  // 0x826F0820
constexpr uint32_t kMemCommit = 0x1000;         // MEM_COMMIT
constexpr uint32_t kMemReserve = 0x2000;        // MEM_RESERVE
constexpr uint32_t kMemRelease = 0x8000;        // MEM_RELEASE
constexpr uint32_t kMemLargePages = 0x20000000; // MEM_LARGE_PAGES
constexpr uint32_t kPageReadWrite = 4;          // PAGE_READWRITE

// The kernel's lock-free lists.
struct XSListEntry // SLIST_ENTRY
{
    XSListEntry* next;
};
struct XSListHeader // SLIST_HEADER, 8 bytes
{
    XSListEntry* next;
    uint16_t depth;
    uint16_t sequence;
};
XSListEntry* InterlockedPopEntrySList(XSListHeader* list); // xboxkrnl.exe, called through 0x82D023FC
XSListEntry* InterlockedPushEntrySList(XSListHeader* list, XSListEntry* entry); // 0x826F3EF0

// The kernel's critical sections, called through 0x82D0233C, 0x82D022EC, 0x82D0231C and 0x82D022FC.
struct XCriticalSection // RTL_CRITICAL_SECTION, 28 bytes
{
    uint32_t unk00[7];
};
void RtlInitializeCriticalSection(XCriticalSection* section);
void RtlEnterCriticalSection(XCriticalSection* section);
int32_t RtlTryEnterCriticalSection(XCriticalSection* section);
void RtlLeaveCriticalSection(XCriticalSection* section);

// XLockFree queues. The 52 bytes of XLOCKFREE_CREATE the game fills in.
struct XLockFreeCreateParams
{
    uint32_t flags; // 0x00, 8 makes a remove wait for an entry
    uint32_t unk04[3];
    int32_t unk10; // 0x10, -1 for the job queues
    uint32_t unk14[2];
    uint32_t structureSize; // 0x1C, 52
    uint32_t unk20[2];
    void* (*allocate)(void* context, uint32_t size); // 0x28
    void (*free)(void* context, void* block);        // 0x2C
    void* context;                                   // 0x30
};
struct XLockFreeQueue;
int32_t XLockFreeCreate(const XLockFreeCreateParams* params, XLockFreeQueue** queue); // 0x82BEAB48
int32_t XLockFreeDestroy(XLockFreeQueue* queue);                                      // 0x82BEACC8
int32_t XLockFreeAddToQueue(XLockFreeQueue* queue, void* item);                       // 0x8222D380
int32_t XLockFreeRemoveFromQueue(XLockFreeQueue* queue, void** item);                 // 0x8224EEF8
int32_t XLockFreeQueueIsEmpty(XLockFreeQueue* queue);                                 // 0x8225CD90

// The pads: XINPUT_STATE, XINPUT_VIBRATION and XINPUT_KEYSTROKE.
struct XInputState
{
    uint32_t packetNumber;
    uint16_t buttons;
    uint8_t leftTrigger;
    uint8_t rightTrigger;
    int16_t thumbLX;
    int16_t thumbLY;
    int16_t thumbRX;
    int16_t thumbRY;
};
struct XInputVibration
{
    uint16_t leftMotorSpeed;
    uint16_t rightMotorSpeed;
};
struct XInputKeystroke // 8 bytes
{
    uint16_t virtualKey;
    char16_t unicode;
    uint16_t flags; // 1 key down, 2 key up, 4 repeat
    uint8_t userIndex;
    uint8_t hidCode;
};
constexpr uint32_t kErrorDeviceNotConnected = 1167;                             // ERROR_DEVICE_NOT_CONNECTED
constexpr uint32_t kXUserIndexAny = 255;                                        // XUSER_INDEX_ANY
uint32_t XInputGetStateForTitle(uint32_t index, XInputState* state);            // 0x821DE800, XInputGetState
uint32_t XInputSetStateForTitle(uint32_t index, XInputVibration* vibration);    // 0x8225CFD0, XInputSetState
uint32_t XInputGetKeystroke(uint32_t index, uint32_t flags, XInputKeystroke* keystroke); // 0x821CC9E8

// The console's settings, its display and the guide's notifications.
struct XVideoMode // XVIDEO_MODE, 48 bytes
{
    uint32_t displayWidth;
    uint32_t displayHeight;
    int32_t isInterlaced;
    int32_t isWideScreen;
    int32_t isHiDef;
    float refreshRate;
    uint32_t videoStandard;
    uint32_t reserved[5];
};
void XGetVideoMode(XVideoMode* mode); // xam.xex, called through 0x82D0242C
uint32_t xconfig_XGetLanguage();      // 0x826F3F30, XGetLanguage
uint32_t XGetLocale();                // 0x826F3FC0
uint32_t XGetGameRegion();            // xam.xex, called through 0x82D0241C
void XEnableScreenSaver(int32_t enable); // 0x826F01E8
void* XNotifyCreateListener(uint64_t areas); // 0x826F06F0
// xam.xex, called through 0x82D0235C and 0x82D023BC.
int32_t XNotifyGetNext(void* listener, uint32_t filter, uint32_t* id, uintptr_t* param);
void XNotifyPositionUI(uint32_t position);
// Fills the party's 0xF08-byte listedFriends through the pointer at 0x82DE6948; 0x80004001 while that's null.
int32_t SharedVf0_util_82C0B3C8(void* friends); // 0x82C0B3C8

struct XUserSigninInfo // XUSER_SIGNIN_INFO
{
    uint64_t xuid;
    uint32_t flags;
    uint32_t state; // 0 not signed in, 1 signed in locally, 2 signed in to Live
    uint32_t guestNumber;
    uint32_t sponsorIndex;
    char name[16];
};
constexpr uint32_t kErrorNoSuchUser = 1317;                                             // ERROR_NO_SUCH_USER
uint32_t XUserGetSigninInfo(uint32_t userIndex, uint32_t flags, XUserSigninInfo* info); // 0x8224F0C8
uint32_t XUserCheckPrivilege(uint32_t userIndex, uint32_t privilege, int32_t* granted); // 0x821D5610

// The rest of XAPI: events, errors, modules and time.
void* CreateEventW(void* attributes, int32_t manualReset, int32_t initialState, const wchar_t* name); // 0x826F0298
int32_t SetEvent(void* event);                                               // 0x82256280
int32_t ResetEvent(void* event);                                             // 0x8222D348
uint32_t WaitForSingleObject(void* handle, uint32_t milliseconds);           // 0x821F3B10
uint32_t WaitForSingleObjectEx(void* handle, uint32_t milliseconds, int32_t alertable); // 0x821B0410
uint32_t j_GetLastError();                                              // 0x826F1A78
void j_SetLastError(uint32_t error);                                    // 0x82274A78
uint32_t GetTickCount();                                                // 0x821CB910
int32_t QueryPerformanceCounter(int64_t* counter);                      // 0x8224B858
int32_t QueryPerformanceFrequency(int64_t* frequency);                  // 0x821F3A60
void j_KeQuerySystemTime(uint64_t* time);                               // 0x826F41C0, 100 ns units since 1601
int32_t EngineInit_SetFloatingPointMode(uint32_t value, uint32_t mask); // 0x82C0E3D0, _controlfp
void* GetModuleHandleA(const char* name);                               // 0x826F4210
void OutputDebugStringA(const char* text);                              // 0x821B3490
void GetLocalTime(XSystemTime* time);                                   // 0x826F4250
bool SystemTimeToFileTime(const XSystemTime* time, uint64_t* fileTime); // 0x826F42E8
bool FileTimeToSystemTime(const uint64_t* fileTime, XSystemTime* time); // 0x826F1AC0
int32_t Class8212503C_util_826F4388(const uint64_t* a, const uint64_t* b); // 0x826F4388; -1, 0 or 1
