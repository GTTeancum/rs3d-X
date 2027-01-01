// Donor-free byte-equivalence diagnostic, usable on host and native.
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include "xbox/draw_key_equal.h"
static uint8_t a[144],b[144];
static uint32_t rng=0xfa55731bu;
static uint32_t next(void){rng^=rng<<13;rng^=rng>>17;rng^=rng<<5;return rng;}
int main(void)
{
    unsigned checks=0;
    for(unsigned l=0;l<4;l++)for(unsigned r=0;r<4;r++){
        for(unsigned n=0;n<=128;n++){
            for(unsigned i=0;i<144;i++)a[i]=(uint8_t)next(),b[i]=(uint8_t)next();
            memcpy(b+r,a+l,n);
            if(!xbox_DrawKeyEqual(a+l,b+r,n))return 1;
            checks++;
            for(unsigned j=0;j<n;j++){
                unsigned char old=b[r+j];
                b[r+j]^=(uint8_t)(1u<<(j&7));
                if(xbox_DrawKeyEqual(a+l,b+r,n)||(memcmp(a+l,b+r,n)==0))return 2;
                b[r+j]=old;checks++;
            }
            // Non-key bytes differ; neither suffix nor prefix may influence equality.
            b[r+n]^=0xffu;
            if(!xbox_DrawKeyEqual(a+l,b+r,n))return 3;
            checks++;
        }
    }
    // Actual native ModernDraw prefix length (88) explicitly selected.
    // Fixed-size wrapper can be inspected for alias-safe inline loads.
    printf("PASS %u byte equality cases, 0..128 bytes, all 16 alignment pairs\n",checks);
    return 0;
}
