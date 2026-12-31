// Verify native registry's real durable replace and original INI wire format.
#include <windows.h>
#include <hal/debug.h>
#include <string.h>
#include <stdio.h>
#include <stdarg.h>
#include "sdl/registry.h"
volatile uint32_t xbox_registry_receipt[16];
static void require(bool ok,unsigned stage)
{
    if(ok)return;
    xbox_registry_receipt[14]=stage;xbox_registry_receipt[15]=0x4641494c;
    for(;;)Sleep(1000);
}
void re_Log(const char *fmt,...)
{
    char b[256];va_list ap;va_start(ap,fmt);vsnprintf(b,sizeof b,fmt,ap);va_end(ap);
    debugPrint("%s\n",b);
}
static bool contains(const char *needle)
{
    FILE *f=fopen(RS3D_REGISTRY_PATH,"r");if(!f)return false;
    char b[512];bool got=false;
    while(fgets(b,sizeof b,f))if(strstr(b,needle))got=true;
    fclose(f);return got;
}
int main(void)
{
    xbox_registry_receipt[0]=0x52535247;
    HKEY a,b;DWORD type=0,n=0,c=0;
    require(RegCreateKeyExA(HKEY_CURRENT_USER,"Software\\Fixture",0,NULL,0,KEY_ALL_ACCESS,NULL,&a,NULL)==0,1);
    // A fresh process on the same persisted disk would recover this byte value.
    xbox_registry_receipt[4]=RegSetValueExA(a,"Example",0,REG_DWORD,(BYTE*)&(DWORD){0xa1b2c3d4},4);
    xbox_registry_receipt[5]=GetLastError();
    require(xbox_registry_receipt[4]==0,2);
    require(contains("Example = 4 d4 c3 b2 a1"),3);
    require(RegOpenKeyExA(HKEY_CURRENT_USER,"software\\fixture",0,KEY_READ,&b)==0,4);
    require(RegQueryValueExA(b,"eXAMPLE",NULL,&type,NULL,&n)==0&&n==4&&type==REG_DWORD,5);
    n=2;c=0x11223344;
    require(RegQueryValueExA(b,"Example",NULL,&type,(BYTE*)&c,&n)==234&&n==4&&c==0x11223344,6);
    n=4;require(RegQueryValueExA(b,"Example",NULL,&type,(BYTE*)&c,&n)==0&&c==0xa1b2c3d4,7);
    xbox_registry_receipt[1]=c;
    // A real existing-file replace must work, not a delete + write promise.
    require(RegSetValueExA(a,"Example",0,REG_DWORD,(BYTE*)&(DWORD){0x01020304},4)==0,8);
    require(contains("Example = 4 04 03 02 01")&&!contains("d4 c3 b2 a1"),9);
    n=4;require(RegQueryValueExA(b,"Example",NULL,&type,(BYTE*)&c,&n)==0&&c==0x01020304,10);
    xbox_registry_receipt[2]=c;
    require(RegSetValueExA(a,"Text",0,REG_SZ,(BYTE*)"Fixture",8)==0&&contains("Text = 1 \"Fixture\""),11);
    require(RegDeleteValueA(b,"example")==0&&!contains("Example ="),12);
    n=4;require(RegQueryValueExA(a,"Example",NULL,&type,(BYTE*)&c,&n)==ERROR_FILE_NOT_FOUND,13);
    require(RegDeleteValueA(a,"missing")==ERROR_FILE_NOT_FOUND,14);
    require(RegCloseKey(a)==0&&RegCloseKey(b)==0,15);
    xbox_registry_receipt[3]=1;xbox_registry_receipt[15]=0x50415353;
    for(;;)Sleep(1000);
}
