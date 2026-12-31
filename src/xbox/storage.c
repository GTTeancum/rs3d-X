#if defined(NXDK)
#include <nxdk/mount.h>
#include "xbox/storage.h"

bool xbox_MountWritable(void)
{
    return nxIsDriveMounted('E') || nxMountDrive('E',"\\Device\\Harddisk0\\Partition1");
}
#endif
