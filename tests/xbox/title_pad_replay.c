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
#include "main/game.h"
#include "xbox/xid_input.h"

typedef struct ReplayEvent {
    char view[64];
    unsigned delay,hold,digital,a,b,x,y,black,white,lt,rt;
    int lx,ly,rx,ry;
} ReplayEvent;
static ReplayEvent events[32];
static unsigned count,next;
static bool loaded,armed,reported,finished;
static DWORD entered,pulse_started;
static unsigned pulse_samples;
#if defined(RS3D_TEST_PROGRESS)
// Also keeps the sparse original throttle edge witness active during the
// separately optional ordinary escort-pilot replay; does not choose input.
int rs3d_TestEscortThrottleActive(void)
{
    return loaded && !finished && next<count && !strncmp(events[next].view,"hud-pilot:",10);
}
#endif
static bool title_active;
static char screen_observation[32];
static unsigned title_state,title_screen,title_selected;
static bool pause_valid,tally_valid;
static unsigned pause_menu,tally_level,tally_mode,tally_phase;
static int pause_row;
static unsigned wheel_length,wheel_index;
static bool wheel_stationary;
static const uint8_t *wheel_chars;
void rs3d_TestWheelObserve(unsigned length,unsigned index,bool stationary,const uint8_t *letters)
{
    wheel_length=length;wheel_index=index;wheel_stationary=stationary;wheel_chars=letters;
}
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
    if(strcmp(now,"mission:5"))pause_valid=false;
    if(strcmp(name,"tally"))tally_valid=false;
    if(strcmp(screen_observation,now)){strcpy(screen_observation,now);re_Log("TEST original screen %s",now);}
}
void rs3d_TestPauseObserve(unsigned menu,int row)
{
    if(!pause_valid||menu!=pause_menu||row!=pause_row)
        re_Log("TEST original pause menu %u row %d",menu,row);
    pause_valid=true;pause_menu=menu;pause_row=row;
}
void rs3d_TestTallyObserve(unsigned level,unsigned mode,unsigned phase)
{
    rs3d_TestScreenObserve("tally",phase);
    tally_valid=true;tally_level=level;tally_mode=mode;tally_phase=phase;
}
#if defined(RS3D_TEST_PROGRESS)
// The candidate reads the game's own HUD mesh output only. Nothing from the
// map, route or mission script is used to pick a direction. Not physical XID.
static bool hud_seen;
static bool pilot_radar_seen;
static unsigned pilot_radar_frame,pilot_radar_enabled,pilot_radar_c;
// The pilot uses coverage of the enabled original HUD radar texture. Never inspect
// actors, blip positions, a target ID, collision state or objective flags.
int rs3d_TestPilotRadarDue(unsigned fr)
{
    return loaded && !finished && next<count && !strncmp(events[next].view,"hud-pilot:",10) && fr%45u==0;
}
void rs3d_TestPilotRadar(unsigned fr,unsigned enabled,unsigned c)
{
    if(!rs3d_TestPilotRadarDue(fr))return;
    pilot_radar_seen=true;pilot_radar_frame=fr;pilot_radar_enabled=enabled;pilot_radar_c=c;
}
static unsigned hud_frame,hud_alpha;
static float hud_lo,hud_hi;
static bool hud_visible(float lo,float hi,unsigned alpha)
{
    return alpha>0 && alpha<=255 && lo>=0.f && lo<8.001f && hi>lo && hi<=lo+8.001f;
}
static int hud_turn(float lo,float hi,unsigned alpha)
{
    if(!hud_visible(lo,hi,alpha)) return 0;
    float center=(lo+hi)*.5f;
    while(center>4.f)center-=8.f;
    float absolute=center<0.f ? -center : center;
    int raw=absolute>1.6f ? 20500 : absolute>.65f ? 14500 : absolute>.16f ? 7600 : 0;
    return center<0.f ? -raw : raw;
}
void rs3d_TestHudArc(float lo,float hi,unsigned alpha)
{
    if(strcmp(screen_observation,"mission:0") || g_GameInfo.level!=1) {hud_seen=false;return;}
    hud_seen=true;hud_frame=g_RenderFrameCount;hud_lo=lo;hud_hi=hi;hud_alpha=alpha;
}
#endif
void rs3d_TestScreenEnd(void)
{
    screen_observation[0]=0;pause_valid=false;tally_valid=false;
#if defined(RS3D_TEST_PROGRESS)
    hud_seen=false;pilot_radar_seen=false;pilot_radar_enabled=pilot_radar_c=0;
#endif
}
static bool event_view(const char *view)
{
    // The title state is only observed by the original loop; it is never set
    // by this test. The optional suffix matches the original menu screen.
    unsigned state,screen,selected;char suffix;
    if(sscanf(view,"pause:%u:%u%c",&state,&selected,&suffix)==2)
        return pause_valid&&!strcmp(screen_observation,"mission:5")&&pause_menu==state&&pause_row==(int)selected;
    if(sscanf(view,"flight:%u:%u%c",&state,&selected,&suffix)==2)
        return !strcmp(screen_observation,"mission:0")&&g_GameInfo.level==state&&g_RenderFrameCount>=selected;
    if(sscanf(view,"title:%u:%u:%u%c",&state,&screen,&selected,&suffix)==3)
        return title_active&&state==title_state&&screen==title_screen&&selected==title_selected;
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
        if(count>=sizeof events/sizeof events[0]){finished=true;break;}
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
#if defined(RS3D_TEST_PROGRESS)
    bool pilot=!strncmp(e->view,"hud-pilot:",10);
    if(pilot || !strncmp(e->view,"hud-escort:",11)){
        // The historical hud-escort profile stays steering only. hud-pilot
        // adds normal analog braking on a broad visible direction arc and
        // sparse ordinary X presses when a prior visible radar texture had
        // a hostile-color texel. Neither cue means a target is in the sights.
        static unsigned active=UINT32_MAX,start,last,last_log,seen_frames,turn_frames;
        static bool began;
        static unsigned pilot_fire_fields,pilot_brake_fields,previous_fire,previous_brake;
        unsigned level,limit;char extra;
        if(pilot && !((e->lt==119 && e->rt==0) || (e->rt==119 && e->lt==0))) {finished=true;return;}
        if(sscanf(e->view+(pilot?10:11),"%u:%u%c",&level,&limit,&extra)!=2 ||
           level!=1 || !limit || limit>12000){finished=true;return;}
        if(active!=next){
            active=next;began=false;seen_frames=turn_frames=0;last=last_log=UINT32_MAX;
            pilot_fire_fields=pilot_brake_fields=0;previous_fire=previous_brake=UINT32_MAX;
        }
        if(began && tally_valid && tally_level==level){
            re_Log("TEST HUD escort end original tally level %u mode %u seen %u turned %u",level,tally_mode,seen_frames,turn_frames);
            if(pilot) re_Log("TEST HUD pilot end actual tally %u firefields %u brakefields %u",
                             tally_mode,pilot_fire_fields,pilot_brake_fields);
            ++next;armed=false;reported=false;return;
        }
        if(strcmp(screen_observation,"mission:0") || g_GameInfo.level!=level)return;
        unsigned frame=g_RenderFrameCount;
        if(!began){start=frame;began=true;
            if(pilot)re_Log("TEST HUD pilot start frame %u brake lt %u rt %u",frame,e->lt,e->rt);
        }
        // A discontinuous frame counter is not a continuation of this attempt.
        if(frame<start || (last!=UINT32_MAX && frame<last)){finished=true;return;}
        if(frame-start>=limit){
            re_Log("TEST HUD escort input horizon frame %u seen %u turned %u",frame,seen_frames,turn_frames);
            ++next;armed=false;reported=false;return;
        }
        bool fresh=hud_seen && frame>=hud_frame && frame-hud_frame<=1;
        int raw=fresh?hud_turn(hud_lo,hud_hi,hud_alpha):0;
        bool visible=fresh && hud_visible(hud_lo,hud_hi,hud_alpha);
        // A span of four octants or more is the displayed half-ring. Use
        // only last completed HUD/texture receipts, never scene coordinates.
        bool brake=pilot && visible && hud_hi-hud_lo>=4.0f;
        bool fire=pilot && visible && pilot_radar_seen && pilot_radar_enabled && pilot_radar_c &&
                  frame>pilot_radar_frame && frame-pilot_radar_frame<=3;
        if(raw || brake || fire){
            uint8_t report[20]={0,20};put16(report+12,raw);
            if(brake){report[10]=(uint8_t)e->lt;report[11]=(uint8_t)e->rt;}
            if(fire)report[6]=255; // normal X pressure, no target selection
            if(!xbox_XidDecode(report,sizeof report,&pads[0])){finished=true;return;}
        }
        if(frame!=last){
            if(fresh&&hud_visible(hud_lo,hud_hi,hud_alpha))++seen_frames;
            if(raw)++turn_frames;
            if(pilot){
                pilot_fire_fields+=fire;pilot_brake_fields+=brake;
                if((unsigned)fire!=previous_fire || (unsigned)brake!=previous_brake || last_log==UINT32_MAX || frame-last_log>=60){
                    bool valid=fresh&&hud_lo>=0.f&&hud_lo<8.001f&&hud_hi>=0.f&&hud_hi<=16.002f;
                    re_Log("TEST HUD pilot frame %u arc %u alpha %u span %d/%d radar %u enabled %u hostilepix %u X %u lt %u rt %u z %d buttons %x totals %u/%u",
                           frame,fresh?hud_frame:UINT32_MAX,fresh?hud_alpha:0,
                           valid?(int)(hud_lo*1000.f):-1,valid?(int)(hud_hi*1000.f):-1,
                           pilot_radar_seen?pilot_radar_frame:UINT32_MAX,pilot_radar_enabled,pilot_radar_c,
                           (unsigned)fire,brake?e->lt:0,brake?e->rt:0,(int)pads[0].z,(unsigned)pads[0].buttons,
                           pilot_fire_fields,pilot_brake_fields);
                    previous_fire=fire;previous_brake=brake;
                }
            }
            if(last_log==UINT32_MAX || frame-last_log>=60){
                // Both sector bounds are finite and bounded by the original
                // geometry contract before converting them for a small log.
                bool valid=fresh && hud_lo>=0.f && hud_lo<8.001f && hud_hi>=0.f && hud_hi<=16.002f;
                re_Log("TEST HUD escort frame %u arcframe %u alpha %u sectors %d/%d rawx %d decoded %d seen %u turned %u",
                    frame,fresh?hud_frame:UINT32_MAX,fresh?hud_alpha:0,
                    valid?(int)(hud_lo*1000.f):-1,valid?(int)(hud_hi*1000.f):-1,raw,pads[0].x,seen_frames,turn_frames);
                last_log=frame;
            }
            last=frame;
        }
        return;
    }
#endif
    if(!strncmp(e->view,"tally-advance:",14)){
        // Mode 2 can leave phase 1 automatically. Do not insist on input at
        // a phase the original already left. Only press A at observed wait
        // phases, separate pulses with real neutral polls, and do not count
        // the event complete until the original actually enters phase 5.
        unsigned level,mode;char trailing;
        if(sscanf(e->view+14,"%u:%u%c",&level,&mode,&trailing)!=2){finished=true;return;}
        if(!tally_valid||level!=tally_level||mode!=tally_mode)return;
        if(tally_phase==5){
            re_Log("TEST PAD REPLAY tally advanced level %u mode %u",level,mode);
            ++next;armed=false;reported=false;return;
        }
        if(tally_phase!=1&&tally_phase!=3)return;
        static unsigned event=UINT32_MAX,phase,attempts,last_tick;
        static bool need_neutral;
        if(event!=next){event=next;phase=UINT32_MAX;need_neutral=false;}
        if(need_neutral){need_neutral=false;return;}
        if(phase!=tally_phase){phase=tally_phase;attempts=0;}
        unsigned now=GetTickCount();
        if(attempts&&(unsigned)(now-last_tick)<600)return;
        if(attempts>=4){finished=true;re_Log("TEST PAD REPLAY tally input not consumed");return;}
        uint8_t report[20]={0,20};report[4]=255;
        if(!xbox_XidDecode(report,sizeof report,&pads[0])){finished=true;return;}
        ++attempts;last_tick=now;need_neutral=true;
        re_Log("TEST PAD REPLAY tally A level %u mode %u phase %u",level,mode,phase);
        return;
    }
    if(!strncmp(e->view,"passcode:",9)){
        // Closed-loop, test-only controller driver. Read the real wheel
        // and length; send ordinary directional or A reports and let the
        // original inertia, settling and menu logic do all actual editing.
        // One neutral report separates commands; no direct state mutation.
        static unsigned active_event=UINT32_MAX,last_length,last_index,attempts;
        static bool neutral_next;
        static int polarity=1,last_direction;
        if(!title_active||title_state!=13||title_screen!=7||title_selected!=0||!wheel_chars)return;
        const char *want=e->view+9;unsigned n=(unsigned)strlen(want);
        if(!n||n>8){finished=true;return;}
        if(active_event!=next){
            active_event=next;last_length=wheel_length;last_index=255;attempts=0;
            neutral_next=false;polarity=1;last_direction=0;
        }
        if(wheel_length>=n){
            re_Log("TEST PAD REPLAY wheel entered %u observed letters",wheel_length);
            ++next;armed=false;reported=false;return;
        }
        if(neutral_next){neutral_next=false;return;}
        if(!wheel_stationary||wheel_index>=29)return;
        if(++attempts>400){finished=true;re_Log("TEST PAD REPLAY wheel timeout");return;}
        unsigned target=0;while(target<29&&wheel_chars[target]!=(uint8_t)want[wheel_length])++target;
        if(target==29){finished=true;return;}
        if(last_length!=wheel_length){last_length=wheel_length;last_direction=0;}
        if(last_direction && last_index<29 && last_index!=wheel_index){
            int diff=(int)wheel_index-(int)last_index;
            if(diff>14)diff-=29;else if(diff<-14)diff+=29;
            if((diff>0)!=(last_direction>0))polarity=-polarity;
        }
        uint8_t report[20]={0,20};
        if(wheel_index==target){
            report[4]=255;
            last_direction=0;
            re_Log("TEST PAD REPLAY observed wheel letter %c at length %u",wheel_chars[wheel_index],wheel_length);
        }else{
            int diff=(int)target-(int)wheel_index;
            if(diff>14)diff-=29;else if(diff<-14)diff+=29;
            int raw=diff>0?polarity:-polarity;
            // Direction sign in the observed wheel index, for calibration.
            last_direction=diff>0?1:-1;
            put16(report+12,raw*22000);
        }
        last_index=wheel_index;neutral_next=true;
        if(!xbox_XidDecode(report,sizeof report,&pads[0]))finished=true;
        return;
    }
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
#if defined(NXDK) && defined(RS3D_TEST_PAD_REPLAY) && defined(RS3D_TEST_PROGRESS)
    if(!reported && !strncmp(e->view,"flight:1:",9) && g_GameInfo.level==1 &&
       !g_InFrontend && !(g_GameInfo.flags&GAMEF_DEMO) && (e->lt || e->rt)){
        re_Log("TEST ordinary trigger packet frame %u event %u lt %u rt %u decodedz %d buttons %x",
               g_RenderFrameCount,next,e->lt,e->rt,(int)pads[0].z,(unsigned)pads[0].buttons);
    }
#endif
    if(!reported){reported=true;pulse_started=now;re_Log("TEST PAD REPLAY synthetic event %u view %s digital %x A %u B %u pads %p original %p selected %u output %x axes %d %d",next,e->view,e->digital,e->a,e->b,pads,g_JoystickStates,g_SelectedJoystick,pads[0].buttons,pads[0].x,pads[0].y);}
}
#endif
