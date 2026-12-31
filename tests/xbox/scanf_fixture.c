// Actual native scanner, synthetic input only. Reproduces the standard
// indented text parsing needed by the original view and Clami file readers.
#include <windows.h>
#include <hal/debug.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <stdlib.h>
volatile uint32_t xbox_scanf_receipt[6];

static void require(int ok, const char *what)
{
    if (!ok) {
        debugPrint("Native scanf failure: %s\n",what);
        xbox_scanf_receipt[5]=0x4641494c;
        for (;;) Sleep(1000);
    }
    ++xbox_scanf_receipt[1];
}
int main(void)
{
    xbox_scanf_receipt[0]=0x52535343;
    char a[16],b[16];
    int v=99,n=-1;
    unsigned long color=0;
    memset(a,0xcd,sizeof a); memset(b,0xcd,sizeof b);
    require(sscanf("\t\t\tTEST  7\r\n","%s %d",a,&v)==2 && !strcmp(a,"TEST") && v==7,"indented token and number");
    require(sscanf("    AZBY","%2s%n",a,&n)==1 && !strcmp(a,"AZ") && n==6,"width excludes leading blanks");
    require(sscanf(" \t one    two\r\n","%s%s",a,b)==2 && !strcmp(a,"one") && !strcmp(b,"two"),"separate conversion");
    require(sscanf(" \t discard  keep  12","%*s %s %d",a,&v)==2 && !strcmp(a,"keep") && v==12,"suppressed assignment");
    require(sscanf(" \t\r\n","%s",a)==EOF,"whitespace-only input failure");
    require(sscanf("  -5 ffffffff","%d %lx",&v,&color)==2 && v==-5 && color==0xfffffffful,"integer compatibility");
    char one='?';
    require(sscanf(" x","%c",&one)==1 && one==' ',"percent c retains whitespace");
    xbox_scanf_receipt[2]=(uint32_t)v;
    xbox_scanf_receipt[3]=(uint32_t)color;
    xbox_scanf_receipt[4]=n;
    xbox_scanf_receipt[5]=0x50415353;
    debugPrint("Native scanf PASS\n");
    for (;;) Sleep(1000);
}
