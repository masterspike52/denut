#pragma once

#include <cstdint>

// Direct3D's resource headers, as the game's code sees them: a few common words, then the GPU's fetch constant.

// D3DFORMATs of the game's textures: the texture format in the low 6 bits, then endianness, tiling, signs and swizzle.
constexpr uint32_t kD3dFormatDxt1 = 0x1A200152;
constexpr uint32_t kD3dFormatDxt3 = 0x1A200153;
constexpr uint32_t kD3dFormatDxt5 = 0x1A200154;
constexpr uint32_t kD3dFormatA8R8G8B8 = 0x18280186;
constexpr uint32_t kD3dFormatL8 = 0x28000102;

constexpr uint32_t kD3dIndex16 = 1; // D3DFMT_INDEX16 and D3DFMT_INDEX32: 0x827E2C70 puts them in the top 3 bits
constexpr uint32_t kD3dIndex32 = 6; // of the index buffer's common word

constexpr uint32_t kD3dUsageCpuCached = 4; // D3DUSAGE_CPU_CACHED_MEMORY, which the game gives the buffers it rewrites

// D3DTexture, 0x34 bytes, and the cube, volume and array textures with it, which D3DResource_GetType tells apart.
struct D3DTexture
{
    uint32_t common;         // 0x00, the type in the low 4 bits, 3 for textures; 0x200000 for CPU-cached memory
    uint32_t referenceCount; // 0x04
    uint32_t fence;          // 0x08, the last the GPU uses it before
    uint32_t readFence;      // 0x0C, likewise for the GPU's writes
    uint32_t identifier;     // 0x10
    uint32_t baseFlush;      // 0x14, the CPU cache lines to flush, first and last; none is 0xFFFF0000
    uint32_t mipFlush;       // 0x18, likewise in the mips
    uint32_t pitchWord;      // 0x1C, the row pitch over 32 in bits 22 to 30, bit 31 tiled; signs in bits 2 to 9
    uint32_t baseAddressWord; // 0x20, level 0's address from bit 12 up, bit 10 for an array; the format in bits 0 to 5
    uint32_t sizeWord;        // 0x24, the size less one: a flat texture's width in bits 0 to 12, height in 13 to 25
    uint32_t swizzleWord;     // 0x28, the swizzle in bits 1 to 12, the exponent bias in 13 to 18, bit 31 has a border
    uint32_t lastLevelWord;   // 0x2C, the first level in bits 2 to 5 and the last in bits 6 to 9
    uint32_t mipAddressWord;  // 0x30, the mips' address from bit 12 up; bit 11 packed tail, dimension in 9 and 10
};
static_assert(sizeof(D3DTexture) == 0x34);

struct D3DVertexBuffer // 32 bytes
{
    uint32_t common; // 0x00, the type in the low 4 bits, 1 for vertex buffers; 0x200000 for CPU-cached memory
    uint32_t referenceCount;  // 0x04
    uint32_t fence;           // 0x08
    uint32_t readFence;       // 0x0C
    uint32_t identifier;      // 0x10
    uint32_t baseFlush;       // 0x14
    uint32_t baseAddressWord; // 0x18, the vertices' address with 3 in the low bits
    uint32_t sizeWord;        // 0x1C, the size in bytes in bits 2 to 25; the low bits are the endianness
};
static_assert(sizeof(D3DVertexBuffer) == 0x20);

struct D3DIndexBuffer // 32 bytes
{
    uint32_t common; // 0x00, the type in the low 4 bits, 2 for index buffers; bit 31 for 32-bit indices
    uint32_t referenceCount; // 0x04
    uint32_t fence;          // 0x08
    uint32_t readFence;      // 0x0C
    uint32_t identifier;     // 0x10
    uint32_t baseFlush;      // 0x14
    uint32_t baseAddress;    // 0x18
    uint32_t size;           // 0x1C, in bytes
};
static_assert(sizeof(D3DIndexBuffer) == 0x20);

// Inlined wherever the game locks a vertex buffer: its address and size without the fetch constant's other bits.
inline uint32_t D3DVertexBuffer_Address(const D3DVertexBuffer* buffer)
{
    return buffer->baseAddressWord & ~3u;
}

inline uint32_t D3DVertexBuffer_Size(const D3DVertexBuffer* buffer)
{
    return buffer->sizeWord & 0x3FFFFFC;
}

// Fill in a header; its data is at the base offset until XGOffsetResourceAddress moves it.
void XGSetVertexBufferHeader(uint32_t length, uint32_t usage, uint32_t pool, uint32_t baseOffset,
                          D3DVertexBuffer* buffer); // 0x827E2BD8, XGSetVertexBufferHeader
void XGSetIndexBufferHeader(uint32_t length, uint32_t usage, uint32_t format, uint32_t pool, uint32_t baseOffset,
                          D3DIndexBuffer* buffer); // 0x827E2C70, XGSetIndexBufferHeader

// Adds an address to where the header has its data, for a texture to its mips too when it has them.
void XGOffsetResourceAddress(void* resource, void* baseAddress); // 0x821B8048
