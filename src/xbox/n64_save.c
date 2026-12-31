#include "xbox/n64_save.h"
#include <string.h>
// A fixed, checked, versioned Xbox-owned file. No serialization of pointers,
// no original game assets and no PC profile files are read or overwritten.
static uint32_t load32(const uint8_t *p)
{
    return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24;
}
static void store32(uint8_t *p,uint32_t v)
{
    for(unsigned i=0;i<4;++i)p[i]=(uint8_t)(v>>(8*i));
}
static uint32_t checksum(const uint8_t *p)
{
    uint32_t h=0x811c9dc5u;
    for(unsigned i=0;i<XBOX_N64_SAVE_BYTES;++i)h=(h^p[i])*0x01000193u;
    return h;
}
static bool valid(const uint8_t *p)
{
    // 11 original 68-byte storage slots at +0x14; console UI exposes 3.
    // mask/current are at +0x300/301, 10 high-score records at +0x302.
    if(!p||(p[0x300]&~7u)||p[0x301]>=3)return false;
    for(unsigned i=0;i<3;++i)if(p[0x300]&(1u<<i)){
        const uint8_t *s=p+0x14+i*68;
        if(!memchr(s,0,21)||s[22]>16||!memchr(s+23,0,32))return false;
    }
    for(unsigned i=0;i<10;++i)
        if(!memchr(p+0x302+i*26,0,20))return false;
    return true;
}
bool xbox_N64SaveEncode(const uint8_t *block,uint8_t *file)
{
    if(!file||!valid(block))return false;
    memcpy(file,"RS64",4);store32(file+4,1);store32(file+8,XBOX_N64_SAVE_BYTES);
    store32(file+12,checksum(block));memcpy(file+16,block,XBOX_N64_SAVE_BYTES);
    return true;
}
bool xbox_N64SaveDecode(const uint8_t *file,size_t size,uint8_t *block)
{
    if(!file||!block||size!=XBOX_N64_SAVE_FILE_BYTES||memcmp(file,"RS64",4)||
       load32(file+4)!=1||load32(file+8)!=XBOX_N64_SAVE_BYTES||
       load32(file+12)!=checksum(file+16)||!valid(file+16))return false;
    memcpy(block,file+16,XBOX_N64_SAVE_BYTES);return true;
}
#if defined(NXDK)
#include <stdio.h>
#include <errno.h>
#include "xbox/storage.h"
#if defined(RS3D_TEST_SAVE_TRANSACTION)
// Donor-free native fixture only. Both paths must be inside a newly
// and exclusively created disposable directory; no real pilot file is used.
const char* rs3d_TestScorePath(bool temporary);
#define SAVE_PATH rs3d_TestScorePath(false)
#define TEMP_PATH rs3d_TestScorePath(true)
#elif defined(RS3D_BOOT_SILENT)
#define SAVE_PATH "E:\\RS3D-N64-test.sav"
#define TEMP_PATH "E:\\RS3D-N64-test.tmp"
#else
#define SAVE_PATH "E:\\RS3D-N64.sav"
#define TEMP_PATH "E:\\RS3D-N64.tmp"
#endif
enum XboxN64Load xbox_N64SaveLoad(uint8_t *block)
{
    if(!xbox_MountWritable())return XBOX_N64_INVALID;
    FILE *f=fopen(SAVE_PATH,"rb");
    if(!f)return errno==ENOENT?XBOX_N64_MISSING:XBOX_N64_INVALID;
    uint8_t file[XBOX_N64_SAVE_FILE_BYTES];
    size_t n=fread(file,1,sizeof file,f);
    int extra=fgetc(f);bool read_ok=!ferror(f);
    if(fclose(f)!=0)read_ok=false;
    return read_ok&&extra==EOF&&xbox_N64SaveDecode(file,n,block)?XBOX_N64_LOADED:XBOX_N64_INVALID;
}
bool xbox_N64SaveWrite(const uint8_t *block)
{
    uint8_t file[XBOX_N64_SAVE_FILE_BYTES];
    if(!xbox_N64SaveEncode(block,file)||!xbox_MountWritable())return false;
    FILE *f=fopen(TEMP_PATH,"wb");if(!f)return false;
    bool ok=fwrite(file,1,sizeof file,f)==sizeof file;
    if(fflush(f)!=0)ok=false;
    if(fclose(f)!=0)ok=false;
    if(ok)ok=xbox_AtomicReplace(TEMP_PATH,SAVE_PATH);
    if(!ok)remove(TEMP_PATH);
    return ok;
}
#endif
