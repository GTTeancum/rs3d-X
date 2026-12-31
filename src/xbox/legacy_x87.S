// NXDK i386 implementation of the original standalone CRT x87 contracts.
// Input doubles use the native cdecl stack; every result stays in ST(0).
// Explicit stack operations avoid clang/COFF's C long-double ABI and GCC
// extended-asm clobber differences. The original _CIacos takes ST(0).
// No exception handlers are installed by these leaf routines.
        .def @feat.00;
        .scl 3;
        .type 0;
        .endef
        .set @feat.00, 1
        .section .rdata,"dr"
        .balign 2
.Lpi_big:
        .byte 0x35,0xc2,0x68,0x21,0xa2,0xda,0x0f,0xc9,0x3e,0x40
.Lqnan:
        .quad 0x7ff8000000000000

        .text
        .macro TRIG name, insn
        .globl \name
\name:
        subl $4,%esp
        fnstcw (%esp)
        movw $0x27f,2(%esp)
        fldcw 2(%esp)
        fldl 8(%esp)
        \insn
        fnstsw %ax
        sahf
        jnp 2f
        fldt .Lpi_big
        fxch %st(1)
1:      fprem1
        fnstsw %ax
        sahf
        jp 1b
        fstp %st(1)
        \insn
2:      fldcw (%esp)
        addl $4,%esp
        ret
        .endm

        TRIG _re_cos,fcos
        TRIG _re_sin,fsin

        .globl _re_sqrt
_re_sqrt:
        subl $4,%esp
        fnstcw (%esp)
        movzwl (%esp),%eax
        andl $0x300,%eax
        orl $0x7f,%eax
        movw %ax,2(%esp)
        fldcw 2(%esp)
        fldl 8(%esp)
        fsqrt
        fldcw (%esp)
        addl $4,%esp
        ret

        .globl _re_CIacos
_re_CIacos:
        // Compare the rounded double without popping the actual argument.
        subl $12,%esp
        fstl 4(%esp)
        fnstcw (%esp)
        movzwl (%esp),%eax
        andl $0x300,%eax
        orl $0x7f,%eax
        movw %ax,2(%esp)
        fldcw 2(%esp)
        cmpl $0,4(%esp)
        jne 1f
        cmpl $0x3ff00000,8(%esp)
        je 2f
        cmpl $0xbff00000,8(%esp)
        je 3f
1:      fld1
        fadd %st(1)
        fld1
        fsub %st(2)
        fmulp
        fsqrt
        fxch %st(1)
        fpatan
        jmp 4f
2:      fstp %st(0)
        fldz
        jmp 4f
3:      fstp %st(0)
        fldpi
4:      fldcw (%esp)
        addl $12,%esp
        ret

        .globl _re_fmod
_re_fmod:
        // CRT special cases: nonfinite operand or zero divisor -> qNaN;
        // either sign of zero dividend -> positive zero.
        movl 16(%esp),%eax
        andl $0x7fffffff,%eax
        movl %eax,%edx
        andl $0x7ff00000,%edx
        cmpl $0x7ff00000,%edx
        je 3f
        orl 12(%esp),%eax
        jz 3f
        movl 8(%esp),%eax
        andl $0x7fffffff,%eax
        movl %eax,%edx
        andl $0x7ff00000,%edx
        cmpl $0x7ff00000,%edx
        je 3f
        orl 4(%esp),%eax
        jz 2f
        fldl 12(%esp)
        fldl 4(%esp)
1:      fprem
        fnstsw %ax
        sahf
        jp 1b
        fstp %st(1)
        ret
2:      fldz
        ret
3:      fldl .Lqnan
        ret

        .globl _re_fabs
_re_fabs:
        fldl 4(%esp)
        fabs
        ret

        .globl _re_ceil
_re_ceil:
        subl $4,%esp
        fnstcw (%esp)
        movw $0x1b7f,2(%esp)
        fldcw 2(%esp)
        fldl 8(%esp)
        frndint
        fldcw (%esp)
        addl $4,%esp
        ret

// C99 lrint: round according to current x87 control word; return 32-bit
// Win32 long. FISTP naturally returns integer indefinite on invalid input
// with masked exceptions and leaves the FPU stack balanced.
        .globl _xbox_lrint
_xbox_lrint:
        fldl 4(%esp)
        subl $4,%esp
        fistpl (%esp)
        popl %eax
        ret

        .globl _xbox_lrintf
_xbox_lrintf:
        flds 4(%esp)
        subl $4,%esp
        fistpl (%esp)
        popl %eax
        ret
