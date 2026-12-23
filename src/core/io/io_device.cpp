#include "core/io/io_device.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>

#include "core/io/io_channel.h"
#include "core/io/io_command.h"
#include "core/io/io_file.h"
#include "libraries/xam.h"

namespace
{
constexpr uint32_t kGenericRead = 0x80000000;
constexpr uint32_t kGenericWrite = 0x40000000;
constexpr uint32_t kShareRead = 1;
constexpr uint32_t kShareWrite = 2;
constexpr uint32_t kCreateAlways = 2;
constexpr uint32_t kOpenExisting = 3;
constexpr uint32_t kOverlappedUnbuffered = 0x60000000; // FILE_FLAG_OVERLAPPED and FILE_FLAG_NO_BUFFERING
constexpr uint32_t kFileBegin = 0;
constexpr uint32_t kErrorHandleEof = 38; // ERROR_HANDLE_EOF
constexpr uint32_t kFailed = 0xFFFFFFFF; // of GetFileSize and SetFilePointer

void* const kNoFile = reinterpret_cast<void*>(intptr_t{-1});               // INVALID_HANDLE_VALUE
void* const kClosedFile = reinterpret_cast<void*>(uintptr_t{0xCDCDCDCDu}); // what Close leaves in the handle

XFileOverlapped* TransferOp(IoTransfer* transfer)
{
    return static_cast<XFileOverlapped*>(transfer->state);
}

uint32_t AlignToSector(const DvdDevice* device, uint32_t size)
{
    const uint32_t sector = device->channel->sectorSize;
    return (size + sector - 1) & ~(sector - 1);
}

// Records the open's error in the result and returns it, as each failing open does.
uint32_t FailTransfer(IoTransfer* transfer)
{
    transfer->result->status.store(j_GetLastError(), std::memory_order_release);
    return j_GetLastError();
}

// 0x826CFFC0. Sends the text to an attached debugger.
void AsyncIo_IoLog(const char* format, ...)
{
    char text[1024];
    va_list args;
    va_start(args, format);
    if (std::vsnprintf(text, sizeof(text), format, args) == -1)
        text[sizeof(text) - 1] = '\0';
    va_end(args);
    OutputDebugStringA(text);
}
} // namespace

// 0x826D5650
uint32_t IoDevice_AllocTransfer(IoDevice* device, IoTransfer** transfer)
{
    const uint32_t stateSize = device->TransferStateSize();
    auto* created = static_cast<IoTransfer*>(IoAlloc(sizeof(IoTransfer) + stateSize));
    *transfer = created;
    created->state = created + 1;
    std::memset(created->state, 0, stateSize);
    device->channel->transfers.push_back(created);
    return 0;
}

DvdDevice::DvdDevice(const char* root_, uint32_t unk0C_) : root(root_), unk0C(unk0C_)
{
}

// 0x826CF8C0
uint32_t DvdDevice::GetSize(IoFile* file, uint32_t* size)
{
    *size = GetFileSize(file->handle, nullptr);
    return *size == kFailed ? j_GetLastError() : 0;
}

// 0x826CF910
uint32_t DvdDevice::OpenRead(IoTransfer* transfer)
{
    IoFile* file = transfer->file;
    char path[264];
    std::sprintf(path, "%s%s", root, file->path);
    void* handle = CreateFileA(path, kGenericRead, kShareRead, nullptr, kOpenExisting, kOverlappedUnbuffered, nullptr);
    file->handle.store(handle);
    return handle != kNoFile ? 0 : FailTransfer(transfer);
}

// 0x826CF9C0
uint32_t DvdDevice::PollOpen(IoTransfer* transfer)
{
    IoFile* file = transfer->file;
    void* handle = file->handle;
    if (handle == kNoFile)
        return transfer->result->status;
    file->size.store(GetFileSize(handle, nullptr));
    return 0;
}

// 0x826CFA28
uint32_t DvdDevice::OpenWrite(IoTransfer* transfer)
{
    IoFile* file = transfer->file;
    char path[264];
    std::sprintf(path, "%s%s", root, file->path);
    void* handle = CreateFileA(path, kGenericRead | kGenericWrite, kShareRead | kShareWrite, nullptr, kCreateAlways,
                               kOverlappedUnbuffered, nullptr);
    file->handle.store(handle);
    return handle != kNoFile ? 0 : FailTransfer(transfer);
}

// 0x826CFAD8
uint32_t DvdDevice::CheckOpen(IoTransfer* transfer)
{
    return transfer->command->file->handle != kNoFile ? 0 : 6; // ERROR_INVALID_HANDLE
}

// 0x826CFB00
uint32_t DvdDevice::Close(IoTransfer* transfer)
{
    IoFile* file = transfer->file;
    const uint32_t closed = CloseHandle(file->handle);
    file->handle.store(kClosedFile);
    return closed ? 0 : FailTransfer(transfer);
}

// 0x826B9BC8
uint32_t DvdDevice::vf7(IoTransfer*)
{
    return 0;
}

// 0x826CFB88
uint32_t DvdDevice::Read(IoTransfer* transfer)
{
    IoFile* file = transfer->file;
    XFileOverlapped* op = TransferOp(transfer);
    op->offset = file->baseOffset + transfer->offset;
    const uint32_t size = AlignToSector(this, transfer->size);
    op->event = CreateEventW(nullptr, 1, 0, nullptr);
    op->offsetHigh = 0;
    op->bytesTransferred = 0;
    op->status = 0;

    uint32_t bytesRead;
    if (!ReadFile(file->handle, transfer->buffer, size, &bytesRead, op))
        return j_GetLastError();
    if (bytesRead)
    {
        AsyncIo_IoLog("Synchronous Read!");
        return 0;
    }

    AsyncIo_IoLog("Failed to read data, EOF\n");
    transfer->result->status.store(j_GetLastError(), std::memory_order_release);
    const uint32_t status = transfer->result->status;
    if (status && status != kIoPending && status != kIoIncomplete)
        return j_GetLastError();
    AsyncIo_IoLog("Reading zero byte file?\n");
    return 0;
}

// 0x826CFC90
uint32_t DvdDevice::GetReadResult(IoTransfer* transfer)
{
    uint32_t transferred;
    if (GetOverlappedResult(transfer->file->handle, TransferOp(transfer), &transferred, 0))
        return 0;
    return j_GetLastError() == kErrorHandleEof ? 0 : j_GetLastError();
}

// 0x826CFCE8. The size check looks at the high word of the file's size, so it grows any file below 4 GB.
uint32_t DvdDevice::Write(IoTransfer* transfer)
{
    IoFile* file = transfer->file;
    XFileOverlapped* op = TransferOp(transfer);
    op->offset = file->baseOffset + transfer->offset;
    const uint32_t size = AlignToSector(this, transfer->size);

    uint32_t sizeHigh;
    GetFileSize(file->handle, &sizeHigh);
    const uint32_t end = size + op->offset;
    if (sizeHigh < end)
    {
        if (SetFilePointer(file->handle, static_cast<int32_t>(end), nullptr, kFileBegin) == kFailed)
            return j_GetLastError();
        if (!SetEndOfFile(file->handle))
            return j_GetLastError();
    }

    op->event = CreateEventW(nullptr, 1, 0, nullptr);
    op->offsetHigh = 0;
    op->status = 0;
    op->bytesTransferred = 0;
    if (SetFilePointer(file->handle, static_cast<int32_t>(op->offset), nullptr, kFileBegin) == kFailed)
        return j_GetLastError();

    uint32_t written;
    const auto* source = static_cast<const uint8_t*>(transfer->buffer) + transfer->offset;
    if (!WriteFile(file->handle, source, size, &written, op))
        return j_GetLastError();
    AsyncIo_IoLog("Synchronous Write!");
    return 0;
}

// 0x826CFE00
uint32_t DvdDevice::Poll(IoTransfer* transfer)
{
    XFileOverlapped* op = TransferOp(transfer);
    if (WaitForSingleObject(op->event, 0) == kWaitTimeout)
        return kIoPending;
    uint32_t transferred;
    if (GetOverlappedResult(transfer->file->handle, op, &transferred, 0))
        return 0;
    return j_GetLastError();
}

// 0x826CFE80
uint32_t DvdDevice::Delete(IoTransfer* transfer)
{
    char path[264];
    std::sprintf(path, "%s%s", root, transfer->file->path);
    return DeleteFileA(path) ? 0 : j_GetLastError();
}

// 0x826B9BC8
uint32_t DvdDevice::vf13(IoTransfer*)
{
    return 0;
}

// 0x826C21E8, 20 in the game.
uint32_t DvdDevice::TransferStateSize()
{
    return sizeof(XFileOverlapped);
}

// 0x826CFED8
void DvdDevice::FinishTransfer(IoTransfer* transfer)
{
    XFileOverlapped* op = TransferOp(transfer);
    if (op->event)
    {
        WaitForSingleObject(op->event, kInfinite);
        CloseHandle(op->event);
    }
}

// 0x826CFF20
IoDevice* DvdDevice::Clone()
{
    return new DvdDevice(root, unk0C);
}
