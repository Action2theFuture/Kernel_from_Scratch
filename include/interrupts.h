#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include "types.h"

/*
 * Interrupt vectors (one IDT entry each):
 *   0x00 - 0x1F   CPU exceptions (Intel SDM Vol. 3, 6.15)
 *   others        free for hardware IRQs and software interrupts
 * Every one of the 256 vectors has a stub in boot/isr.asm.
 */
#define IDT_ENTRIES         256
#define EXCEPTION_COUNT     32

/*
 * Registers saved on the stack by an interrupt, lowest address first (the
 * reverse of the push order). Built by isr_common (boot/isr.asm) on top of what
 * the stub and the CPU pushed. The handler may modify it: the values are put
 * back in the registers by popa / iret on return.
 */
struct interrupt_frame
{
    uint32_t    gs, fs, es, ds;                         /* pushed by isr_common */
    uint32_t    edi, esi, ebp, esp_pusha, ebx, edx, ecx, eax;  /* pusha */
    uint32_t    vector, error_code;                     /* pushed by the stub */
    uint32_t    eip, cs, eflags;                        /* pushed by the CPU */
    /* no useresp / ss: we never come from ring 3 yet */
};

typedef void (*interrupt_handler_t)(struct interrupt_frame *frame);

/* IDT: fill the 256 gates with the stubs and load it with lidt (kernel/idt.c). */
void                idt_init(void);
void                idt_print(void);

/* Call `handler` when `vector` fires. Returns the previous handler (or NULL). */
interrupt_handler_t interrupt_register(uint8_t vector, interrupt_handler_t handler);
uint32_t            interrupt_count(uint8_t vector);
/* Entry point from boot/isr.asm (isr_common). */
void                interrupt_dispatch(struct interrupt_frame *frame);

const char          *exception_name(uint32_t vector);
bool                exception_has_error_code(uint32_t vector);

#endif
