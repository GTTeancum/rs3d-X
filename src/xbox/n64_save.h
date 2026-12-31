#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>
// Original game's N64-style settings/slots/high-score block, retained as
// its exact 32-bit little-endian PC representation on the Xbox.
enum { XBOX_N64_SAVE_BYTES=0x414, XBOX_N64_SAVE_FILE_BYTES=0x424 };
enum XboxN64Load { XBOX_N64_MISSING=0, XBOX_N64_LOADED=1, XBOX_N64_INVALID=2 };
bool xbox_N64SaveEncode(const uint8_t *block,uint8_t *file);
bool xbox_N64SaveDecode(const uint8_t *file,size_t size,uint8_t *block);
#if defined(NXDK)
enum XboxN64Load xbox_N64SaveLoad(uint8_t *block);
bool xbox_N64SaveWrite(const uint8_t *block);
#endif
