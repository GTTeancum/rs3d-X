#if defined(NXDK) && defined(RE_STANDALONE)
#include <windows.h>

// NXDK CRT's ordinary main enters the original standalone startup.
int WINAPI WinMain(HINSTANCE instance, HINSTANCE previous, LPSTR args, int show);

int main(void)
{
    // Xbox title launches do not carry Win32 command-line arguments.
    static char empty_args[] = "";
    return WinMain(NULL, NULL, empty_args, 0);
}
#endif
