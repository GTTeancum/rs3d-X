#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef uint32_t u32; typedef struct {u32 w[9];} ModernVert;typedef struct {u32 k[22],first,count;} ModernDraw;
typedef struct HalMesh {struct HalMesh *next,*prev; u32 *polys,numPolys;} HalMesh;
#define HALPOLY_SKIP 0x100u
#include "xbox/mesh_sort_guard.h"
static unsigned mode,nAlloc,nLog;static char logline[12][256];
void re_Log(const char *fmt,...){va_list ap;va_start(ap,fmt);assert(nLog<12);vsnprintf(logline[nLog++],256,fmt,ap);va_end(ap);}
static void *controlled(void *p,size_t n){nAlloc++;return mode&&nAlloc==mode?NULL:realloc(p,n);}
#define MODERN_NATIVE_TL_QUEUE 1
#define NXDK 1
#define RS3D_NV2A_QUEUE_SEED 16384
#define RS3D_NV2A_MODEL_GUARDS 1
#define realloc controlled
#include "body.inl"
#undef realloc
static void queue(void){
 ModernDraw k={0};mode=1;assert(!Reserve(&k,3)&&!s_outMax);mode=2;assert(!Reserve(&k,6)&&!s_outMax);
 mode=4;assert(!Reserve(&k,6)&&s_outMax==16384&&!s_drawMax);mode=5;assert(!Reserve(&k,9)&&!s_drawMax);
 assert(nLog==2&&strstr(logline[0],"kind verts")&&strstr(logline[1],"kind runs"));
 assert(!s_outCount&&!s_drawCount&&queueLoss.calls==4&&queueLoss.rows==24&&queueLoss.tris==8&&queueLoss.kinds==3);
 mode=0;assert(Reserve(&k,3)&&s_outCount==3&&s_drawCount==1&&s_drawMax==512);QUEUE_LOSS_LIST();
 assert(nLog==3&&strstr(logline[2],"list 1 kinds 3 requests 00000000:00000004 rows 00000000:00000018 tris 00000000:00000008"));
 QUEUE_LOSS_LIST();assert(nLog==3&&queueLoss.list==2&&!queueLoss.rows);
 queueLoss.calls=0xffffffffull;queueLoss.rows=0xffffffffull;queueLoss.tris=0xffffffffull;QUEUE_LOSS_NOTE(0,32768,6);QUEUE_LOSS_LIST();
 assert(strstr(logline[4],"requests 00000001:00000000 rows 00000001:00000005 tris 00000001:00000001"));free(s_out);free(s_draws);
}
static u32 rec[3004][3]; static struct {u32 left, slots[XBOX_MESH_SORT_NODES],right;} guarded;
static unsigned writes;
static unsigned attempt(HalMesh *head,XboxMeshSortGuard *why){
 unsigned status=xbox_MeshSortCheck(head,why);if(status)return status;
 for(const HalMesh*m=head;m;m=m->next){const u32*p=m->polys;for(u32 i=0;i<m->numPolys;i++){
 if(!(p[0]&HALPOLY_SKIP)){assert(writes<XBOX_MESH_SORT_NODES);guarded.slots[writes++]=i;}p+=(p[1]>>24)&63;}}
 return 0;
}
static void sort(void){
 for(unsigned i=0;i<3004;i++)rec[i][1]=3u<<24;
 guarded.left=0x0badbee5;guarded.right=0x1234abcd;XboxMeshSortGuard w={0};HalMesh a={0},b={0};a.next=&b;a.numPolys=2600;b.numPolys=400;
 assert(!xbox_MeshSortCheck(NULL,&w));assert(!xbox_MeshSortCheck(&a,&w)); /* header-only, no polygon memory */
 a.polys=rec[0];b.polys=rec[2600];assert(!attempt(&a,&w)&&writes==3000);b.numPolys=401;writes=0;
 assert(attempt(&a,&w)==XBOX_MESH_SORT_FULL&&writes==0&&w.occupied==3000&&w.mesh==1&&w.row==400);
 rec[10][0]=HALPOLY_SKIP;assert(!attempt(&a,&w)&&writes==3000);b.numPolys=404;rec[10][0]=0;writes=0;
 for(unsigned i=0;i<4;i++){rec[2871+i][0]=HALPOLY_SKIP;}assert(!attempt(&a,&w)&&writes==3000);
 b.numPolys=399;writes=0;assert(!attempt(&a,&w)&&writes==2995);
 a.numPolys=1;b.numPolys=UINT32_MAX;b.polys=0;assert(xbox_MeshSortCheck(&a,&w)==XBOX_MESH_SORT_RECORD&&w.mesh==1);
 rec[0][1]=0;a.numPolys=3001;assert(xbox_MeshSortCheck(&a,&w)==XBOX_MESH_SORT_RECORD&&w.occupied==0);
 assert(guarded.left==0x0badbee5&&guarded.right==0x1234abcd);
}
int main(void){queue();sort();puts("PASS real Reserve: two arenas, four refusals => 24 rows/8 triangles, no lost previous allocation; 64-bit carry; exact 3000 multi-mesh nodes, skipped-row admission, overflow before writes/mutation, intact canaries");}
