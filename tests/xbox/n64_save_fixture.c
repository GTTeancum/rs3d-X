// Synthetic console-save serialization regression, no game bytes.
#include "xbox/n64_save.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

int main(void)
{
    uint8_t block[XBOX_N64_SAVE_BYTES]={0},file[XBOX_N64_SAVE_FILE_BYTES],out[XBOX_N64_SAVE_BYTES];
    block[0x300]=7;block[0x301]=2;
    for(unsigned i=0;i<3;++i){
        uint8_t *s=block+0x14+68*i;
        s[0]='A'+i;s[1]='X';s[2]='Z';
        s[21]=(uint8_t)i;s[22]=(uint8_t)(i+1);
        memcpy(s+23,"01/01/2000",10);
    }
    for(unsigned i=0;i<10;++i){
        uint8_t *s=block+0x302+26*i;
        s[0]='A'+i;s[20]=(uint8_t)i;
    }
    assert(xbox_N64SaveEncode(block,file));
    assert(xbox_N64SaveDecode(file,sizeof file,out)&&!memcmp(block,out,sizeof block));
    unsigned corrupt=0;
    for(unsigned i=0;i<sizeof file;++i){
        file[i]^=1;memset(out,0x5a,sizeof out);
        assert(!xbox_N64SaveDecode(file,sizeof file,out));
        for(unsigned j=0;j<sizeof out;++j)assert(out[j]==0x5a);
        file[i]^=1;++corrupt;
    }
    assert(!xbox_N64SaveDecode(file,sizeof file-1,out));
    assert(!xbox_N64SaveDecode(file,sizeof file+1,out));
    block[0x301]=3;assert(!xbox_N64SaveEncode(block,file));block[0x301]=2;
    block[0x300]=0x80;assert(!xbox_N64SaveEncode(block,file));block[0x300]=7;
    memset(block+0x14,'A',21);assert(!xbox_N64SaveEncode(block,file));
    puts("N64 save: three-slot round-trip, complete single-byte corruption and bounds rejected");
    printf("%u corrupted bytes checked\n",corrupt);
    return 0;
}
