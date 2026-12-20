#include "timer.h"
#include "interrupts.h"
#include "io.h"

/*
 * PIT (Programmable Interval Timer): counts down from a start number at a fixed
 * speed, sends a signal at 0, then starts again.
 */
#define PIT_CHANNEL0  0x40        /* data port of counter 0 */
#define PIT_COMMAND   0x43        /* command port */
#define PIT_FREQUENCY 1193182     /* counts per second, cannot be changed */

/* Counter 0, start number sent in two bytes (low, then high), repeat forever. */
#define PIT_CMD_REPEAT 0x36

/* Changed by an interrupt: volatile makes the compiler read it again each time. */
static volatile uint32_t g_ticks;

static void timer_tick(struct interrupt_frame *frame)
{
    (void)frame;
    g_ticks++;
}

uint32_t timer_ticks(void)
{
    return g_ticks;
}

void timer_init(void)
{
    uint16_t start = PIT_FREQUENCY / TIMER_HZ;      /* 11931 for 100 Hz */

    outb(PIT_COMMAND, PIT_CMD_REPEAT);
    outb(PIT_CHANNEL0, (uint8_t)(start & 0xFF));    /* low 8 bits */
    outb(PIT_CHANNEL0, (uint8_t)(start >> 8));      /* high 8 bits */

    irq_register(IRQ_TIMER, timer_tick);
}
