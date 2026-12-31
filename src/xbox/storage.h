#pragma once
#if defined(NXDK)
#include <stdbool.h>
// Mount the existing console E: data partition if not already mounted.
// Never formats, replaces, or unmounts any drive.
bool xbox_MountWritable(void);
#endif
