// Native x87 ABI/precision diagnostic using independent mathematical checks.
#include <windows.h>
#include <hal/debug.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

double __cdecl re_cos(double);
double __cdecl re_sin(double);
double __cdecl re_sqrt(double);
double __cdecl re_fmod(double, double);
double __cdecl re_fabs(double);
double __cdecl re_ceil(double);
long __cdecl xbox_lrint(double);
long __cdecl xbox_lrintf(float);
volatile uint32_t xbox_x87_receipt[6];

static void fail(const char *what)
{
    debugPrint("CRT X87 FAIL: %s\n", what);
    abort();
}

static uint16_t readcw(void)
{
    uint16_t x;
    __asm__ volatile("fnstcw %0" : "=m"(x));
    return x;
}

static void writecw(uint16_t x)
{
    __asm__ volatile("fldcw %0" :: "m"(x));
}

static double ci_acos(double x)
{
    double out;
    __asm__ volatile("fldl %1\n\tcall _re_CIacos\n\tfstpl %0"
                     : "=m"(out) : "m"(x) : "eax", "ecx", "edx", "cc", "memory", "st");
    return out;
}

static void raw_cos(double x, unsigned char out[10])
{
    __asm__ volatile("fldl %1\n\tsubl $8, %%esp\n\tfstpl (%%esp)\n\t"
                     "call _re_cos\n\taddl $8, %%esp\n\tfstpt %0"
                     : "=m"(*(unsigned char (*)[10])out) : "m"(x)
                     : "eax", "ecx", "edx", "cc", "memory", "st");
}

static void check(double actual, double expected)
{
    if (!isfinite(actual) || fabs(actual - expected) > 1e-10)
        fail("math mismatch");
    ++xbox_x87_receipt[1];
}

int main(void)
{
    xbox_x87_receipt[0] = 0x52535838; // RSX8: actual guest main
    uint16_t saved = readcw();
    writecw(0x27f);
    for (int i = -64; i <= 64; ++i) {
        double x = i / 8.0;
        check(re_cos(x), cos(x));
        check(re_sin(x), sin(x));
        check(re_sqrt(x*x + 1.0), sqrt(x*x + 1.0));
        check(re_fmod(x, 1.75), fmod(x, 1.75));
        check(re_fabs(x), fabs(x));
        check(re_ceil(x), ceil(x));
        check(ci_acos(i / 64.0), acos(i / 64.0));
        if (readcw() != 0x27f)
            fail("FPU control word changed");
    }
    if (!isnan(re_fmod(1.0, 0.0)) || !isnan(re_fmod(INFINITY, 1.0)) ||
        !isnan(re_fmod(1.0, INFINITY)) || signbit(re_fmod(-0.0, 1.0)))
        fail("CRT exceptional case");

    // Compare all ten significant ST(0) result bytes against the same
    // hardware instruction at the same control word, not a C double return.
    unsigned char actual[10], expected[10];
    double x = 0.375;
    raw_cos(x, actual);
    __asm__ volatile("fldl %1\n\tfcos\n\tfstpt %0"
                     : "=m"(expected) : "m"(x) : "st");
    if (memcmp(actual, expected, sizeof actual))
        fail("extended ST(0) return");
    xbox_x87_receipt[2] = 1;
    // Explicit current x87 rounding modes: ties-to-even, down, up,
    // toward zero. Test the single and double entry points independently.
    static const double values[] = {-2.5,-1.5,-0.5,-0.25,0.25,0.5,1.5,2.5};
    static const long expectedRound[4][8] = {
        {-2,-2,0,0,0,0,2,2},
        {-3,-2,-1,-1,0,0,1,2},
        {-2,-1,0,0,1,1,2,3},
        {-2,-1,0,0,0,0,1,2}
    };
    for (unsigned mode=0; mode<4; ++mode) {
        uint16_t cw=(uint16_t)(0x27f | (mode<<10));
        writecw(cw);
        for (unsigned i=0;i<8;++i) {
            if (xbox_lrint(values[i])!=expectedRound[mode][i] ||
                xbox_lrintf((float)values[i])!=expectedRound[mode][i] ||
                readcw()!=cw)
                fail("native lrint rounding/control word");
            xbox_x87_receipt[5]+=2;
        }
    }
    writecw(0x27f);
    if (xbox_lrint(2147483648.0)!=INT32_MIN ||
        xbox_lrintf(-2147483648.0f)!=INT32_MIN)
        fail("native lrint integer range");
    xbox_x87_receipt[5]+=2;
    __asm__ volatile("fnclex");
    xbox_x87_receipt[3] = readcw();
    writecw(saved);
    xbox_x87_receipt[4] = 0x50415353;
    debugPrint("CRT X87 NATIVE PASS %u comparisons\n", xbox_x87_receipt[1]);
    for (;;)
        Sleep(1000);
}
