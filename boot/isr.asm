; boot/isr.asm - interrupt entry points (KFS-4).
;
; When an interrupt arrives the CPU pushes eflags, cs and eip (+ an error code
; for some exceptions), then jumps to the address stored in the IDT gate. A C
; function cannot be that target: it does not preserve the registers of the
; interrupted code and it returns with `ret` instead of `iret`.
;
; Each of the 256 stubs below brings the stack to the same layout:
;
;   [error code or 0] [vector]  -> jump to isr_common
;
; isr_common saves every register, which completes the `struct interrupt_frame`
; of include/interrupts.h, and calls interrupt_dispatch(frame).

bits 32

KERNEL_DATA_SEL equ 0x10

extern interrupt_dispatch

; Exceptions for which the CPU pushes an error code (Intel SDM Vol. 3, 6.13):
; 8 #DF, 10 #TS, 11 #NP, 12 #SS, 13 #GP, 14 #PF, 17 #AC, 21 #CP, 29 #VC, 30 #SX
%define HAS_ERROR_CODE(n) ((n) == 8 || ((n) >= 10 && (n) <= 14) || (n) == 17 || (n) == 21 || (n) == 29 || (n) == 30)

section .text

; ------------------------------------------------------------------ stubs --
%assign i 0
%rep 256
isr%[i]:
%if HAS_ERROR_CODE(i)
    push dword i                ; the CPU already pushed the error code
%else
    push dword 0                ; dummy error code: same frame for every vector
    push dword i
%endif
    jmp  isr_common
%assign i i+1
%endrep

; ------------------------------------------------------------ common path --
isr_common:
    pusha                       ; eax, ecx, edx, ebx, esp, ebp, esi, edi
    push ds
    push es
    push fs
    push gs

    mov  ax, KERNEL_DATA_SEL    ; known-good data segments for the C code
    mov  ds, ax
    mov  es, ax
    mov  fs, ax
    mov  gs, ax
    cld                         ; the C ABI expects the direction flag clear

    push esp                    ; arg: struct interrupt_frame *
    call interrupt_dispatch
    add  esp, 4

    pop  gs
    pop  fs
    pop  es
    pop  ds
    popa                        ; the handler may have changed the saved values
    add  esp, 8                 ; drop vector + error code
    iret                        ; pops eip, cs, eflags: the interrupted code resumes

; -------------------------------------------------- software interrupts --
; `int` only takes an immediate, so the shell command "int <n>" calls
; soft_int_table + 4 * n, which holds "int n ; ret" (padded to 4 bytes).
global soft_int_table
align 4
soft_int_table:
%assign i 0
%rep 256
    int  i
    ret
    align 4
%assign i i+1
%endrep

; ------------------------------------------------------- table for idt.c --
section .rodata
global isr_stub_table
align 4
isr_stub_table:
%assign i 0
%rep 256
    dd isr%[i]
%assign i i+1
%endrep

section .note.GNU-stack noalloc noexec nowrite progbits
