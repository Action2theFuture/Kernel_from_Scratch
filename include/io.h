#ifndef IO_H
#define IO_H

#include "types.h"

/* x86 port I/O helpers (used by the VGA cursor, keyboard, ...). */

/*
 * Send one byte to a device. Each device listens on its own port numbers. Ports
 * are not memory addresses: a C pointer cannot reach them, only the CPU
 * instructions `out` (send) and `in` (read) can.
 *   outb(0x43, 0x36)     sends 0x36 to the port 0x43 (the timer)
 *
 * "a"(value)   the value goes in the register al
 * "Nd"(port)   the port is written in the instruction (0-255) or goes in dx
 * volatile     the compiler must keep every write: the device sees each one
 */
static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static inline void outw(uint16_t port, uint16_t value)
{
    __asm__ volatile ("outw %0, %1" : : "a"(value), "Nd"(port));
}

static inline void halt_forever(void)
{
    for (;;)
        __asm__ volatile ("cli; hlt");
}

#endif
