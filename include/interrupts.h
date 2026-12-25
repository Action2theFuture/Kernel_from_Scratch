#ifndef INTERRUPTS_H
#define INTERRUPTS_H

#include "types.h"

/*
 * Interrupt vectors (one IDT entry each):
 *   0x00 - 0x1F   CPU exceptions (Intel SDM Vol. 3, 6.15)
 *   0x20 - 0x2F   hardware interrupts, IRQ 0 - 15
 *   others        free for software interrupts
 * Every one of the 256 vectors has a stub in boot/isr.asm.
 */
#define IDT_ENTRIES         256
#define EXCEPTION_COUNT     32

/*
 * Three kinds of events use the IDT. Only the second one is an IRQ:
 *   CPU exception        from the CPU, while it runs an instruction   0x00 - 0x1F
 *   IRQ                  from a device: timer, keyboard               0x20 - 0x2F
 *   software interrupt   from the instruction `int n`                 e.g. 0x80 (system calls)
 *
 * IRQ means "interrupt request": the signal a device sends to ask for the CPU.
 * So an IRQ is always a hardware interrupt, never one of the other two.
 * Devices are numbered from 0, and IRQ n uses the vector IRQ_BASE + n.
 */
#define IRQ_BASE            0x20
#define IRQ_COUNT           16
#define IRQ_TIMER           0
#define IRQ_KEYBOARD        1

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

/*
 * Call `handler` each time hardware interrupt `irq` (IRQ_TIMER, IRQ_KEYBOARD)
 * arrives, and open its line. The EOI is sent after the handler (drivers/pic.c).
 */
void                irq_register(uint8_t irq, interrupt_handler_t handler);

/*
 * Accept hardware interrupts (sti) or hold them back (cli).
 * Do not enable them before the PIC sends its IRQs to IRQ_BASE: by default the
 * timer arrives as vector 0x08, which is a double fault for the CPU.
 */
static inline void interrupts_enable(void)
{
    __asm__ volatile ("sti" : : : "memory");
}

static inline void interrupts_disable(void)
{
    __asm__ volatile ("cli" : : : "memory");
}

#endif
