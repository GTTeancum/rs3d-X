#pragma once
#if defined(NXDK)
#include <stdbool.h>
// Mount the existing console E: data partition if not already mounted.
// Never formats, replaces, or unmounts any drive.
bool xbox_MountWritable(void);
// Real same-volume rename with ReplaceIfExists; false leaves source intact.
bool xbox_AtomicReplace(const char *from,const char *to);
#endif
