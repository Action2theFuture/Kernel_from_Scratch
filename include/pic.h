#ifndef PIC_H
#define PIC_H

/* Move the 16 hardware interrupts to IRQ_BASE and keep them all closed. */
void pic_init(void);

#endif
