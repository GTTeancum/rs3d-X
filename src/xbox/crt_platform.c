// Native CRT compatibility for the original standalone address aliases.
#if defined(NXDK)
#include <windows.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <errno.h>
#include <stdlib.h>
#include "re/hook.h"

char *_strupr(char *s){
    if(s)for(char *p=s;*p;++p)if(*p>='a'&&*p<='z')*p-=32;
    return s;
}
int _isctype(int c,int mask){
    if(c<0||c>127)return 0;
    int bits=(isupper(c)?1:0)|(islower(c)?2:0)|(isdigit(c)?4:0)|(isspace(c)?8:0)|
        (ispunct(c)?0x10:0)|(iscntrl(c)?0x20:0)|(c==' '?0x40:0)|(isxdigit(c)?0x80:0)|(isalpha(c)?0x100:0);
    return bits&mask;
}
void _splitpath(const char *path,char *drive,char *dir,char *name,char *ext){
    const char *p=path;if(p[0]&&p[1]==':')p+=2;
    const char *base=p,*dot=NULL;
    for(const char *q=p;*q;++q)if(*q=='\\'||*q=='/')base=q+1;
    for(const char *q=base;*q;++q)if(*q=='.')dot=q;
    if(!dot)dot=base+strlen(base);
    if(drive)sprintf(drive,"%.*s",(int)(p-path),path);
    if(dir)sprintf(dir,"%.*s",(int)(base-p),p);
    if(name)sprintf(name,"%.*s",(int)(dot-base),base);
    if(ext)strcpy(ext,dot);
}
long _filelength(int fd){(void)fd;errno=EBADF;return -1;} // NXDK has no POSIX descriptors
int _putenv(const char *s){(void)s;errno=ENOSYS;return -1;}
int _getch(void){re_Log("Console keyboard input unavailable.");return -1;}
#endif
