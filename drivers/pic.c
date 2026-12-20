#include "pic.h"
#include "interrupts.h"
#include "io.h"

/*
 * PIC (8259): collects the signals of the devices and sends them to the CPU one
 * at a time, with a vector number. There are two, with 8 lines each: the second
 * one is connected to line 2 of the first one.
 */
#define PIC1_COMMAND 0x20
#define PIC1_DATA    0x21
#define PIC2_COMMAND 0xA0
#define PIC2_DATA    0xA1

#define PIC_START_SETUP 0x11    /* start the setup, three more values follow */
#define PIC_8086_MODE   0x01    /* mode for x86 CPUs */
#define PIC2_LINE       2       /* line of the first PIC used by the second */

#define PIC_EOI 0x20    /* "end of interrupt": this signal is handled */

#define IRQ_COUNT 16

static interrupt_handler_t g_irq_handlers[IRQ_COUNT];

/* Old PICs are slow: writing to the unused port 0x80 gives them time. */
static void pic_write(uint16_t port, uint8_t value)
{
    outb(port, value);
    outb(0x80, 0);
}

void pic_init(void)
{
    /* 1. start the setup */
    pic_write(PIC1_COMMAND, PIC_START_SETUP);
    pic_write(PIC2_COMMAND, PIC_START_SETUP);

    /* 2. first vector of each PIC */
    pic_write(PIC1_DATA, IRQ_BASE);             /* IRQ 0-7:  0x20-0x27 */
    pic_write(PIC2_DATA, IRQ_BASE + 8);         /* IRQ 8-15: 0x28-0x2F */

    /* 3. how they are connected */
    pic_write(PIC1_DATA, 1 << PIC2_LINE);       /* one bit per line: bit 2 */
    pic_write(PIC2_DATA, PIC2_LINE);            /* the line number itself */

    /* 4. mode */
    pic_write(PIC1_DATA, PIC_8086_MODE);
    pic_write(PIC2_DATA, PIC_8086_MODE);

    /* Close every line (1 = closed), except the one of the second PIC. */
    pic_write(PIC1_DATA, (uint8_t)~(1 << PIC2_LINE));
    pic_write(PIC2_DATA, 0xFF);
}

/* Tell the PIC that interrupt `irq` is handled, so it can send the next one. */
static void send_eoi(uint8_t irq)
{
    if (irq >= 8)
        outb(PIC2_COMMAND, PIC_EOI);
    outb(PIC1_COMMAND, PIC_EOI); /* IRQ 8-15 also went through the first PIC */
}

/* Every hardware interrupt comes here: run its handler, then send the EOI. */
static void irq_entry(struct interrupt_frame *frame)
{
    uint8_t irq = (uint8_t)(frame->vector - IRQ_BASE);

    g_irq_handlers[irq](frame);
    send_eoi(irq);
}

static void open_line(uint8_t irq)
{
    uint16_t port = irq < 8 ? PIC1_DATA : PIC2_DATA;

    outb(port, (uint8_t)(inb(port) & ~(1 << (irq % 8)))); /* 0 = open */
}

/* The line is opened last: the handler must be ready before the first signal. */
void irq_register(uint8_t irq, interrupt_handler_t handler)
{
    if (irq >= IRQ_COUNT)
        return;
    g_irq_handlers[irq] = handler;
    interrupt_register((uint8_t)(IRQ_BASE + irq), irq_entry);
    open_line(irq);
}
