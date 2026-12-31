#if defined(NXDK)
#include <nxdk/mount.h>
#include <windows.h>
#include <xboxkrnl/xboxkrnl.h>
#include "xbox/storage.h"

bool xbox_MountWritable(void)
{
    return nxIsDriveMounted('E') || nxMountDrive('E',"\\Device\\Harddisk0\\Partition1");
}
bool xbox_AtomicReplace(const char *from,const char *to)
{
    if(!from||!to)return false;
    ANSI_STRING path;
    OBJECT_ATTRIBUTES oa;
    IO_STATUS_BLOCK io;
    HANDLE h;
    RtlInitAnsiString(&path,from);
    InitializeObjectAttributes(&oa,&path,OBJ_CASE_INSENSITIVE,ObDosDevicesDirectory(),NULL);
    NTSTATUS status=NtOpenFile(&h,DELETE|SYNCHRONIZE,&oa,&io,
        FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,FILE_SYNCHRONOUS_IO_NONALERT);
    if(!NT_SUCCESS(status))return false;
    FILE_RENAME_INFORMATION rename={.ReplaceIfExists=TRUE,.RootDirectory=ObDosDevicesDirectory()};
    RtlInitAnsiString(&rename.FileName,to);
    status=NtSetInformationFile(h,&io,&rename,sizeof rename,FileRenameInformation);
    NtClose(h);
    return NT_SUCCESS(status);
}
#endif
