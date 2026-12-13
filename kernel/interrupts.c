#include "interrupts.h"
#include "io.h"
#include "printk.h"
#include "vga.h"

static interrupt_handler_t  g_handlers[IDT_ENTRIES];
static volatile uint32_t    g_counts[IDT_ENTRIES];

/* Names from the KFS-4 subject (Intel SDM Vol. 3, table 6-1). */
static const char *const g_exception_names[EXCEPTION_COUNT] = {
    "Division by zero",             /* 0x00 #DE */
    "Debug",                        /* 0x01 #DB */
    "NMI",                          /* 0x02 */
    "Breakpoint",                   /* 0x03 #BP */
    "Overflow",                     /* 0x04 #OF */
    "Bound range exceeded",         /* 0x05 #BR */
    "Invalid opcode",               /* 0x06 #UD */
    "Coprocessor not available",    /* 0x07 #NM */
    "Double fault",                 /* 0x08 #DF */
    "Coprocessor segment overrun",  /* 0x09 */
    "Invalid TSS",                  /* 0x0A #TS */
    "Segment not present",          /* 0x0B #NP */
    "Stack fault",                  /* 0x0C #SS */
    "General protection fault",     /* 0x0D #GP */
    "Page fault",                   /* 0x0E #PF */
    "Reserved",                     /* 0x0F */
    "Math fault",                   /* 0x10 #MF */
    "Alignment check",              /* 0x11 #AC */
    "Machine check",                /* 0x12 #MC */
    "SIMD floating-point",          /* 0x13 #XM */
    "Virtualization",               /* 0x14 #VE */
    "Control protection",           /* 0x15 #CP */
    "Reserved", "Reserved", "Reserved", "Reserved", "Reserved", "Reserved",
    "Hypervisor injection",         /* 0x1C #HV */
    "VMM communication",            /* 0x1D #VC */
    "Security exception",           /* 0x1E #SX */
    "Reserved",
};

const char *exception_name(uint32_t vector)
{
    return vector < EXCEPTION_COUNT ? g_exception_names[vector] : "not an exception";
}

/* Same list as HAS_ERROR_CODE in boot/isr.asm. */
bool exception_has_error_code(uint32_t vector)
{
    return vector == 8 || (vector >= 10 && vector <= 14) || vector == 17
        || vector == 21 || vector == 29 || vector == 30;
}

interrupt_handler_t interrupt_register(uint8_t vector, interrupt_handler_t handler)
{
    interrupt_handler_t old = g_handlers[vector];

    g_handlers[vector] = handler;
    return old;
}

uint32_t interrupt_count(uint8_t vector)
{
    return g_counts[vector];
}

/* Trap: the saved eip is already the next instruction, so returning resumes the code. */
static bool is_trap(uint32_t vector)
{
    return vector == 0x01       /* #DB */
        || vector == 0x03       /* #BP: int3 */
        || vector == 0x04;      /* #OF: into with OF set */
}

/*
 * Exceptions nobody registered a handler for.
 * A fault saves the address of the instruction that failed: returning would run
 * it again and fail again, forever. Without a way to repair the cause, stop.
 */
static void handle_exception(const struct interrupt_frame *frame)
{
    bool trap = is_trap(frame->vector);

    vga_set_color(trap ? VGA_COLOR_YELLOW : VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
    printk("exception 0x%02x: %s (error code 0x%x) at eip=0x%08x\n", frame->vector,
           exception_name(frame->vector), frame->error_code, frame->eip);
    if (!trap)
    {
        printk("cannot resume a fault: CPU halted");
        halt_forever();
    }
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
}

/* Called by isr_common (boot/isr.asm) for every vector. */
void interrupt_dispatch(struct interrupt_frame *frame)
{
    uint32_t vector = frame->vector;

    g_counts[vector]++;

    if (g_handlers[vector])
        g_handlers[vector](frame);
    else if (vector < EXCEPTION_COUNT)
        handle_exception(frame);
    else
    {
        vga_set_color(VGA_COLOR_YELLOW, VGA_COLOR_BLACK);
        printk("unhandled interrupt 0x%02x (no handler registered)\n", vector);
        vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    }
}
