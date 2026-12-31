// Opt-in private Xemu menu regression input. This is a synthetic test signal,
// NOT an emulator USB receipt or a physical controller. It never runs in an
// ordinary build. A real, valid attached controller and the naturally loaded
// original view are prerequisites. Nothing changes game state or jumps to
// internal routines. The synthetic report uses the production XID decoder.
#if defined(NXDK) && defined(RS3D_TEST_PAD_REPLAY)
#include <windows.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "re/hook.h"
#include "gsys/input.h"
#include "xbox/xid_input.h"

typedef struct ReplayEvent {
    char view[64];
    unsigned delay,hold,digital,a,b,x,y,black,white,lt,rt;
    int lx,ly,rx,ry;
} ReplayEvent;
static ReplayEvent events[16];
static unsigned count,next;
static bool loaded,armed,reported,finished;
static DWORD entered,pulse_started;
static unsigned pulse_samples;
static bool title_active;
static char screen_observation[32];
static unsigned title_state,title_screen,title_selected;
void rs3d_TestTitleObserve(unsigned state,unsigned screen,unsigned selected)
{
    if(!title_active||state!=title_state||screen!=title_screen||selected!=title_selected)
        re_Log("TEST TITLE original state %u screen %u selected %u",state,screen,selected);
    title_active=true;title_state=state;title_screen=screen;title_selected=selected;
}
void rs3d_TestTitleEnd(void){title_active=false;}
void rs3d_TestScreenObserve(const char *name,unsigned state)
{
    char now[32];
    snprintf(now,sizeof now,"%s:%u",name,state);
    if(strcmp(screen_observation,now)){strcpy(screen_observation,now);re_Log("TEST original screen %s",now);}
}
void rs3d_TestScreenEnd(void){screen_observation[0]=0;}
static bool event_view(const char *view)
{
    // The title state is only observed by the original loop; it is never set
    // by this test. The optional suffix matches the original menu screen.
    unsigned state,screen;char suffix;
    if(sscanf(view,"title:%u:%u%c",&state,&screen,&suffix)==2)
        return title_active&&state==title_state&&screen==title_screen;
    if(sscanf(view,"title:%u%c",&state,&suffix)==1)
        return title_active&&state==title_state;
    if(!strncmp(view,"bridge:",7)||!strncmp(view,"hangar:",7)||!strncmp(view,"mission:",8)||
       !strncmp(view,"scroller:",9)||!strncmp(view,"cutscene:",9))
        return strcmp(screen_observation,view)==0;
    return _stricmp(g_viewName,view)==0&&g_fettFrameCounter>=2;
}

static void load_script(void)
{
    loaded=true;
    FILE *f=fopen("D:\\RS3D_TEST_PAD.TXT","rb");
    if(!f){re_Log("TEST PAD REPLAY missing script; disabled");finished=true;return;}
    char line[256];
    while(fgets(line,sizeof line,f)){
        if(line[0]=='#'||line[0]=='\r'||line[0]=='\n')continue;
        if(count>=16){finished=true;break;}
        ReplayEvent *e=&events[count];
        if(sscanf(line,"%63s %u %u %x %u %u %u %u %u %u %u %u %d %d %d %d",
          e->view,&e->delay,&e->hold,&e->digital,&e->a,&e->b,&e->x,&e->y,&e->black,&e->white,
          &e->lt,&e->rt,&e->lx,&e->ly,&e->rx,&e->ry)!=16||
          e->delay>30000||e->hold<50||e->hold>3000||e->digital>255||e->a>255||e->b>255||
          e->x>255||e->y>255||e->black>255||e->white>255||e->lt>255||e->rt>255||
          e->lx<-32768||e->lx>32767||e->ly<-32768||e->ly>32767||
          e->rx<-32768||e->rx>32767||e->ry<-32768||e->ry>32767){
            finished=true;break;
        }
        ++count;
    }
    fclose(f);
    re_Log("TEST PAD REPLAY synthetic events %u enabled %d",count,!finished);
}
static void put16(uint8_t *p,int value){p[0]=(uint8_t)value;p[1]=(uint8_t)((uint16_t)value>>8);}
void rs3d_TestPadReplay(GsysJoystickState *pads)
{
    if(!loaded)load_script();
    if(finished||next>=count||!pads||g_SelectedJoystick!=0)return;
    if(!pads[0].valid||xbox_XidCount()==0)return;
    // A non-neutral real input disables the diagnostic; never override it.
    if(pads[0].buttons||pads[0].pov[0]!=-1||pads[0].x||pads[0].y||pads[0].rx||pads[0].ry||pads[0].z){
        finished=true;re_Log("TEST PAD REPLAY real nonneutral input; disabled");return;
    }
    ReplayEvent *e=&events[next];
    if(!event_view(e->view)){
        if(armed){
            // A completed test report may cause the original screen to
            // change before its hold time expires. End that pulse on the
            // transition; never resend it on some later return to the view.
            if(reported){re_Log("TEST PAD REPLAY event %u ended at observed view change after %u samples",next,pulse_samples);++next;}
            else re_Log("TEST PAD REPLAY view changed; waiting for %s",e->view);
            armed=false;reported=false;
        }
        return;
    }
    if(!armed){armed=true;reported=false;pulse_samples=0;entered=GetTickCount();}
    const DWORD now=GetTickCount();
    if(!reported && now-entered<e->delay)return;
    // Measure the hold from the first *delivered* sample, not from the
    // requested time. A slow guest may cross a nominal window between
    // game polls; never classify a never-delivered pulse as completed.
    if(reported && now-pulse_started>=e->hold){
        re_Log("TEST PAD REPLAY event %u ended after %u samples",next,pulse_samples);
        ++next;armed=false;reported=false;return;
    }
    uint8_t report[20]={0,20};
    put16(report+2,e->digital);
    report[4]=(uint8_t)e->a;report[5]=(uint8_t)e->b;report[6]=(uint8_t)e->x;report[7]=(uint8_t)e->y;
    report[8]=(uint8_t)e->black;report[9]=(uint8_t)e->white;report[10]=(uint8_t)e->lt;report[11]=(uint8_t)e->rt;
    put16(report+12,e->lx);put16(report+14,e->ly);put16(report+16,e->rx);put16(report+18,e->ry);
    if(!xbox_XidDecode(report,sizeof report,&pads[0])){finished=true;re_Log("TEST PAD REPLAY decoder refusal");return;}
    ++pulse_samples;
    if(!reported){reported=true;pulse_started=now;re_Log("TEST PAD REPLAY synthetic event %u view %s digital %x A %u B %u pads %p original %p selected %u output %x axes %d %d",next,e->view,e->digital,e->a,e->b,pads,g_JoystickStates,g_SelectedJoystick,pads[0].buttons,pads[0].x,pads[0].y);}
}
#endif
