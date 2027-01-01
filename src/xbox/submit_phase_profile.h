#pragma once
#include <stdint.h>
// Passive, test-only. One rotating whole submission per 32 eligible calls;
// the inexpensive predictor advances independently of draw count and flips.
#if defined(RS3D_NV2A_SUBMIT_PHASES) && defined(RS3D_NV2A_PROFILE) && defined(RS3D_NV2A_DETAIL_PROFILE)
#define XBOX_SUBMIT_PHASE_OBSERVER 1
enum { XSP_PREFLIGHT,XSP_STATE,XSP_CLIP,XSP_CHECK,XSP_FENCE,XSP_PACK,XSP_DRIVER,XSP_COUNT };
extern unsigned xbox_sp_gate; // 0 off/unsampled, 1 original submit, 2 its flush only
void xbox_sp_open(uint32_t kernel_ms);
void xbox_sp_close(unsigned ok,uint32_t kernel_ms,uint32_t in,uint32_t out,uint32_t packets);
void xbox_sp_mark(unsigned phase);
void xbox_sp_packet_open(uint32_t n);
void xbox_sp_packet_close(void);
#define XSP_OUTER(p) do{if(xbox_sp_gate==1)xbox_sp_mark(p);}while(0)
#define XSP_NATIVE(p) do{if(xbox_sp_gate==2)xbox_sp_mark(p);}while(0)
#define XSP_OPEN_PACKET(n) do{if(xbox_sp_gate==1)xbox_sp_packet_open(n);}while(0)
#define XSP_CLOSE_PACKET() do{if(xbox_sp_gate==2)xbox_sp_packet_close();}while(0)
#else
#define XSP_OUTER(p) ((void)0)
#define XSP_NATIVE(p) ((void)0)
#define XSP_OPEN_PACKET(n) ((void)0)
#define XSP_CLOSE_PACKET() ((void)0)
#endif
