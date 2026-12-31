#if defined(NXDK) && defined(RE_STANDALONE)
#include <windows.h>
#include <hal/debug.h>
#include "xbox/storage.h"
#include "re/hook.h"
#ifdef RS3D_BOOT_SILENT
volatile uint32_t xbox_boot_receipt[4];
#endif

// NXDK CRT's ordinary main enters the original standalone startup.
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show);

int main(void)
{
    // Xbox title launches do not carry Win32 command-line arguments.
    static char empty_args[] = "";
#ifdef RS3D_BOOT_SILENT
    xbox_boot_receipt[0]=0x52534254;
#endif
    if (!xbox_MountWritable())
        debugPrint("Rogue Squadron: writable Xbox data volume unavailable.\n");
    else {
        // Original profile and high-score directory on the real writable volume.
        CreateDirectoryA("E:\\RS3DPlayerProfiles",NULL);
        CreateDirectoryA("E:\\RS3DPlayerProfiles\\Backup",NULL);
    }
#ifdef RS3D_BOOT_SILENT
    xbox_boot_receipt[1]=1;
    int result=WinMain(NULL,NULL,empty_args,0);
    xbox_boot_receipt[2]=(uint32_t)result;
    xbox_boot_receipt[3]=0x5245544e; // the title actually returned
    re_Log("Private Xbox boot test returned %d",result);
    for(;;)Sleep(1000); // preserve the real failure log for QMP
#else
    return WinMain(NULL, NULL, empty_args, 0);
#endif
}
#endif
