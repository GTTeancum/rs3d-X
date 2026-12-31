#if defined(NXDK)
#define RS3D_PATH_IMPL
#include "xbox/path.h"
#include <string.h>
#include <errno.h>
#include <direct.h>

bool xbox_Path(const char *s,char out[MAX_PATH])
{
    if(!s||!*s||!out)return false;
    char buf[MAX_PATH];size_t n=strlen(s);
    if(n>=sizeof buf-4)return false;
    for(size_t i=0;i<=n;++i)buf[i]=s[i]=='/'?'\\':s[i];
    // Device namespace paths already include their real kernel root.
    if(!strncmp(buf,"\\Device\\",8)||!strncmp(buf,"\\??\\",4)){
        memcpy(out,buf,n+1);return true;
    }
    const char *p=buf;
    // Keep the original logical profile namespace writable, including
    // the high-score path stored in the original standalone data.
    const char *rel=p;
    while(rel[0]=='.'&&rel[1]=='\\')rel+=2;
    if(!_strnicmp(rel,"PlayerProfiles",14)&&(rel[14]=='\\'||rel[14]==0)){
        rel+=14;
        int bytes=snprintf(out,MAX_PATH,"E:\\RS3DPlayerProfiles%s",rel);
        return bytes>=0&&bytes<MAX_PATH;
    }
    unsigned at=0;
    if(p[1]==':'){
        if(!((p[0]>='A'&&p[0]<='Z')||(p[0]>='a'&&p[0]<='z')))return false;
        out[at++]=p[0];p+=2;
    }else out[at++]='D';
    out[at++]=':';out[at++]='\\';
    // Dot-relative paths are confined to the owning title directory.
    while(*p=='\\')++p;
    while(*p){
        const char *q=p;while(*q&&*q!='\\')++q;
        size_t bytes=(size_t)(q-p);
        if(bytes==1&&p[0]=='.'){}
        else if(bytes==2&&p[0]=='.'&&p[1]=='.'){
            if(at<=3)return false;
            if(out[at-1]=='\\')--at;
            while(at>3&&out[at-1]!='\\')--at;
        }else{
            if(at>3&&out[at-1]!='\\')out[at++]='\\';
            if(at+bytes>=MAX_PATH)return false;
            memcpy(out+at,p,bytes);at+=(unsigned)bytes;
        }
        p=q;while(*p=='\\')++p;
    }
    out[at]=0;return true;
}
FILE *xbox_fopen(const char *name,const char *mode){
    char p[MAX_PATH];if(!xbox_Path(name,p)){errno=EINVAL;return NULL;}
    FILE *f=fopen(p,mode);
#ifdef RS3D_BOOT_SILENT
    static unsigned opens;
    if(opens++<200){extern void re_Log(const char *,...);re_Log("File %s %s -> %s",mode,p,f?"opened":"missing");}
#endif
    return f;
}
int xbox_remove(const char *name){
    char p[MAX_PATH];if(!xbox_Path(name,p)){errno=EINVAL;return -1;}return remove(p);
}
int xbox_rename(const char *from,const char *to){
    char a[MAX_PATH],b[MAX_PATH];if(!xbox_Path(from,a)||!xbox_Path(to,b)){errno=EINVAL;return -1;}
    return rename(a,b);
}
int xbox_mkdir(const char *name){
    char p[MAX_PATH];if(!xbox_Path(name,p)){errno=EINVAL;return -1;}return _mkdir(p);
}
HANDLE xbox_CreateFileA(LPCSTR name,DWORD access,DWORD share,LPSECURITY_ATTRIBUTES sa,DWORD disp,DWORD flags,HANDLE templ){
    char p[MAX_PATH];if(!xbox_Path(name,p)){SetLastError(ERROR_PATH_NOT_FOUND);return INVALID_HANDLE_VALUE;}
    return CreateFileA(p,access,share,sa,disp,flags,templ);
}
HANDLE xbox_FindFirstFileA(LPCSTR name,LPWIN32_FIND_DATAA out){
    char p[MAX_PATH];if(!xbox_Path(name,p)){SetLastError(ERROR_PATH_NOT_FOUND);return INVALID_HANDLE_VALUE;}
    return FindFirstFileA(p,out);
}
DWORD xbox_GetFileAttributesA(LPCSTR name){
    char p[MAX_PATH];if(!xbox_Path(name,p)){SetLastError(ERROR_PATH_NOT_FOUND);return INVALID_FILE_ATTRIBUTES;}
    return GetFileAttributesA(p);
}
#endif
