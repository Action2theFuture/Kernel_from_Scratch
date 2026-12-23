#include "interrupts.h"
#include "gdt.h"
#include "printk.h"
#include "vga.h"
#include "symbols.h"

/*
 * IDT gate descriptor, 8 bytes (Intel SDM Vol. 3, 6.11):
 *   offset 0-15 | selector | 0 | type_attr | offset 16-31
 * type_attr = P | DPL (2 bits) | 0 | gate type (4 bits)
 */
struct idt_entry
{
    uint16_t    offset_low;
    uint16_t    selector;       /* code segment of the handler (GDT_KERNEL_CODE) */
    uint8_t     zero;
    uint8_t     type_attr;
    uint16_t    offset_high;
} __attribute__((packed));

/* Operand of lidt: 16-bit size - 1, then 32-bit linear address. */
struct idt_ptr
{
    uint16_t    limit;
    uint32_t    base;
} __attribute__((packed));

_Static_assert(sizeof(struct idt_entry) == 8, "an IDT gate is 8 bytes");
_Static_assert(sizeof(struct idt_ptr) == 6, "the lidt operand is 6 bytes");

/* P=1, DPL=0, 32-bit interrupt gate (0xE): the CPU clears IF on entry. */
#define IDT_GATE_KERNEL     0x8E

extern const uint32_t   isr_stub_table[IDT_ENTRIES];   /* boot/isr.asm */

static struct idt_entry g_idt[IDT_ENTRIES] __attribute__((aligned(8)));

static void idt_set_gate(uint8_t vector, uint32_t handler, uint16_t selector, uint8_t type_attr)
{
    g_idt[vector].offset_low = handler & 0xFFFF;
    g_idt[vector].selector = selector;
    g_idt[vector].zero = 0;
    g_idt[vector].type_attr = type_attr;
    g_idt[vector].offset_high = (handler >> 16) & 0xFFFF;
}

void idt_init(void)
{
    struct idt_ptr ptr;

    for (size_t vector = 0; vector < IDT_ENTRIES; vector++)
        idt_set_gate((uint8_t)vector, isr_stub_table[vector], GDT_KERNEL_CODE, IDT_GATE_KERNEL);

    ptr.limit = sizeof(g_idt) - 1;
    ptr.base = (uint32_t)g_idt;
    __asm__ volatile ("lidt %0" : : "m"(ptr));
}

/* --------------------------------------------------------------- display -- */

static uint32_t gate_offset(const struct idt_entry *gate)
{
    return (uint32_t)gate->offset_low | ((uint32_t)gate->offset_high << 16);
}

static const char *vector_name(uint32_t vector)
{
    if (vector < EXCEPTION_COUNT)
        return exception_name(vector);
    if (vector == IRQ_BASE + IRQ_TIMER)
        return "Timer (IRQ 0)";
    return "unused";
}

static void print_gate(uint32_t vector)
{
    const struct idt_entry  *gate = &g_idt[vector];
    uint32_t                offset = 0;
    const char              *stub = symbol_lookup(gate_offset(gate), &offset);

    printk("0x%02x  %08x %-6s %04x  %02x   %u %7u %s\n", vector, gate_offset(gate),
           stub ? stub : "??", gate->selector, gate->type_attr, (gate->type_attr >> 5) & 3u,
           interrupt_count((uint8_t)vector), vector_name(vector));
}

/* Read back from the CPU (sidt) and from the table in memory. */
void idt_print(void)
{
    struct idt_ptr  ptr;
    uint32_t        present = 0;

    __asm__ volatile ("sidt %0" : "=m"(ptr));
    for (size_t i = 0; i < IDT_ENTRIES; i++)
        if (g_idt[i].type_attr & 0x80)
            present++;

    printk("IDTR base=%p limit=%u (%u gates, %u present)\n", (void *)ptr.base, ptr.limit,
           (uint32_t)(ptr.limit + 1) / (uint32_t)sizeof(struct idt_entry), present);
    vga_set_color(VGA_COLOR_YELLOW, VGA_COLOR_BLACK);
    printk("vec   handler  stub   sel   type dpl count name\n");
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    for (uint32_t v = 0; v <= 0x0E; v++)
        print_gate(v);
    print_gate(IRQ_BASE + IRQ_TIMER);
    printk("(0x0f-0x1f: other exceptions, the rest: unused stubs)\n");
}
