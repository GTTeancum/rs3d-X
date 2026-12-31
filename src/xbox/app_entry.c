#if defined(NXDK) && defined(RE_STANDALONE)
#include <windows.h>
#include <hal/debug.h>
#include "xbox/storage.h"

// NXDK CRT's ordinary main enters the original standalone startup.
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show);

int main(void)
{
    // Xbox title launches do not carry Win32 command-line arguments.
    static char empty_args[] = "";
    if (!xbox_MountWritable())
        debugPrint("Rogue Squadron: writable Xbox data volume unavailable.\n");
    return WinMain(NULL, NULL, empty_args, 0);
}
#endif
