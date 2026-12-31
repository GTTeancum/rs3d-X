// Donor-free media; all pilot/leaderboard fields below are generated. Uses
// the actual save writer, FATX publication and decoder, never a real pilot.
// It stages the two transaction schedules. It does not execute a title win.
#include <windows.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include "xbox/n64_save.h"
#include "xbox/storage.h"

volatile uint32_t xbox_save_transaction_receipt[32];
static char folder[54],save_path[75],temp_path[75];
static bool own;
static unsigned writes,reads;
static uint8_t old[XBOX_N64_SAVE_BYTES],pending[XBOX_N64_SAVE_BYTES],
               complete[XBOX_N64_SAVE_BYTES],scratch[XBOX_N64_SAVE_BYTES];
const char* rs3d_TestScorePath(bool temporary){return own?(temporary?temp_path:save_path):NULL;}
static void stop(unsigned where){
    xbox_save_transaction_receipt[29]=(uint32_t)GetLastError();
    xbox_save_transaction_receipt[30]=where;
    xbox_save_transaction_receipt[31]=where?0x4641494cu:0x50415353u;
    for(;;)Sleep(1000);
}
#define NEED(x,n) do{if(!(x))stop(n);}while(0)
static void snapshot(const uint8_t *want,unsigned fail){
    memset(scratch,0xBD,sizeof scratch);
    NEED(xbox_N64SaveLoad(scratch)==XBOX_N64_LOADED,fail);
    NEED(memcmp(scratch,want,sizeof scratch)==0,fail+1);
    xbox_save_transaction_receipt[5]=++reads;
    xbox_save_transaction_receipt[6]+=sizeof scratch;
}
static void publish(const uint8_t *record,unsigned fail){
    NEED(xbox_N64SaveWrite(record),fail);xbox_save_transaction_receipt[4]=++writes;
    snapshot(record,fail+1);
}
static void blocked(const uint8_t *want,unsigned fail){
    // No simulated errno or injected rename. Blocking the disposable
    // TEMP name with a directory must refuse the real staging-file open.
    NEED(CreateDirectoryA(temp_path,NULL),fail);
    NEED(!xbox_N64SaveWrite(complete),fail+1);
    DWORD attr=GetFileAttributesA(temp_path);
    NEED(attr!=INVALID_FILE_ATTRIBUTES&&(attr&FILE_ATTRIBUTE_DIRECTORY),fail+2);
    snapshot(want,fail+3);
    NEED(RemoveDirectoryA(temp_path),fail+5);
    ++xbox_save_transaction_receipt[9];
}
int main(void){
    xbox_save_transaction_receipt[0]=0x52535154u;xbox_save_transaction_receipt[1]=1;
    NEED(xbox_MountWritable(),1);
    // FILE_CREATE semantics in NXDK: never reuse, overwrite or remove any
    // pre-existing path. Retry with another short FATX component.
    DWORD stamp=GetTickCount();
    for(unsigned try=0;try<64&&!own;try++){
        snprintf(folder,sizeof folder,"E:\\RS3D-Q-%08lx-%02u",(unsigned long)stamp,try);
        if(CreateDirectoryA(folder,NULL))own=true;
    }
    NEED(own,2);
    snprintf(save_path,sizeof save_path,"%s\\proof.sav",folder);
    snprintf(temp_path,sizeof temp_path,"%s\\staging.tmp",folder);
    xbox_save_transaction_receipt[2]=1;
    NEED(xbox_N64SaveLoad(scratch)==XBOX_N64_MISSING,3);
    for(unsigned level=0;level<19;level++){
        unsigned slot=level%3,grade=1+(level/3+slot)%3;
        xbox_save_transaction_receipt[3]=level;
        memset(old,0,sizeof old);old[0x300]=(uint8_t)(1u<<slot);old[0x301]=(uint8_t)slot;
        uint8_t *s=old+0x14+68*slot;s[0]='X';s[1]='A'+slot;s[2]='R';s[64]=(uint8_t)(slot+1);
        memcpy(old+0x302,"OLD",4);
        memcpy(pending,old,sizeof pending);memcpy(pending+0x302,"NEW",4);
        pending[0x302+20]=(uint8_t)level;unsigned pts=1u<<((grade-1)*5);
        pending[0x302+22]=(uint8_t)pts;pending[0x302+23]=(uint8_t)(pts>>8);
        pending[0x302+24]=(uint8_t)(slot+1);
        memcpy(complete,pending,sizeof complete);s=complete+0x14+68*slot;
        s[22]=(uint8_t)(level<16?level+1:16);
        s[55+level/4]=(uint8_t)(grade<<((level%4)*2));s[21]=(uint8_t)((1u<<(grade-1))/4);
        NEED(memcmp(pending,old,sizeof old)!=0&&memcmp(pending,complete,sizeof old)!=0,4);
        // Baseline: first publication is new board, old slot. A subsequent
        // real refused storage operation demonstrably leaves that mix.
        publish(old,10);publish(pending,15);blocked(pending,20);
        ++xbox_save_transaction_receipt[7];
        // Candidate schedule: construct both updates without publishing the
        // first alone. Failed staging leaves all old, final write all new.
        publish(old,30);snapshot(old,35);blocked(old,40);
        ++xbox_save_transaction_receipt[8];
        publish(complete,50);++xbox_save_transaction_receipt[10];
        xbox_save_transaction_receipt[11]|=1u<<slot;
        xbox_save_transaction_receipt[12]|=1u<<grade;
    }
    NEED(writes==76&&reads==133&&xbox_save_transaction_receipt[9]==38,60);
    // Delete only the privately created file and exclusively owned empty
    // directory; no helper ever touches production/test pilot slots.
    NEED(DeleteFileA(save_path),61);
    NEED(xbox_N64SaveLoad(scratch)==XBOX_N64_MISSING,62);
    NEED(RemoveDirectoryA(folder),63);
    own=false;xbox_save_transaction_receipt[13]=1;stop(0);
}
