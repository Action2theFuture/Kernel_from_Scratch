#ifndef TIMER_H
#define TIMER_H

#define TIMER_HZ    100     /* interrupts per second */

/* Set the speed of the timer. No interrupt arrives until its line is opened. */
void timer_init(void);

#endif
