#ifndef TIMER_H
#define TIMER_H

#include "types.h"

#define TIMER_HZ 100     /* interrupts per second */

/* Set the speed of the timer and count its interrupts. */
void timer_init(void);

/* Number of timer interrupts since boot: TIMER_HZ per second. */
uint32_t timer_ticks(void);

#endif
