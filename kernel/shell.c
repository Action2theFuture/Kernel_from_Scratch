#include "shell.h"
#include "types.h"
#include "io.h"
#include "string.h"
#include "vga.h"
#include "printk.h"
#include "keyboard.h"
#include "gdt.h"
#include "stack.h"
#include "interrupts.h"
#include "timer.h"

#define PROMPT          "kfs> "
#define PROMPT_LEN      5
/* prompt + line must fit on one row: Backspace cannot go back to the previous row */
#define LINE_MAX        (VGA_WIDTH - PROMPT_LEN - 1)

#define QEMU_SHUTDOWN_PORT  0x604   /* QEMU (PIIX4 ACPI) power-off port */
#define QEMU_SHUTDOWN_VALUE 0x2000

struct shell_line
{
    char    buf[LINE_MAX + 1];
    size_t  len;
};

struct shell_command
{
    const char  *name;
    const char  *help;
    void        (*run)(const char *args);
};

static struct shell_line g_lines[VGA_NUM_SCREENS];

extern const uint8_t    soft_int_table[];   /* boot/isr.asm: "int n; ret" every 4 bytes */

static void print_prompt(void)
{
    vga_set_color(VGA_COLOR_LIGHT_CYAN, VGA_COLOR_BLACK);
    printk(PROMPT);
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
}

static void print_error(const char *message)
{
    vga_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
    printk("%s", message);
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
}

/* ------------------------------------------------------------- commands -- */

static void cmd_help(const char *args);

static void cmd_clear(const char *args)
{
    (void)args;
    vga_clear();
}

static void cmd_echo(const char *args)
{
    printk("%s\n", args);
}

static void cmd_gdt(const char *args)
{
    (void)args;
    gdt_print();
}

static void cmd_stack(const char *args)
{
    (void)args;
    print_kernel_stack(8);
}

static void cmd_idt(const char *args)
{
    (void)args;
    idt_print();
}

/* Read the ticks once: the timer may change them between two reads. */
static void cmd_uptime(const char *args)
{
    uint32_t ticks = timer_ticks();

    (void)args;
    printk("up %u.%02u s (%u ticks)\n", ticks / TIMER_HZ,
           ticks % TIMER_HZ * 100 / TIMER_HZ, ticks);
}

static void cmd_int(const char *args)
{
    uint32_t vector;

    if (!parse_u32(args, &vector) || vector >= IDT_ENTRIES)
    {
        print_error("usage: int <vector 0-255, decimal or 0x..>\n");
        return;
    }
    if (exception_has_error_code(vector))
    {
        /* `int n` never pushes an error code: the stub would build a shifted frame */
        printk("int 0x%02x (%s): refused, `int` pushes no error code.\n",
               vector, exception_name(vector));
        printk("Use 'fault gp' for a real #GP with its error code.\n");
        return;
    }
    if (vector >= IRQ_BASE && vector < IRQ_BASE + IRQ_COUNT)
    {
        /* its handler would run without a signal: `int 0x20` would add a tick */
        printk("int 0x%02x (IRQ %u): refused, only a device sends it.\n",
               vector, vector - IRQ_BASE);
        return;
    }
    ((void (*)(void))(soft_int_table + vector * 4))();
    printk("back from int 0x%02x\n", vector);
}

/* Real CPU exceptions, raised by the instruction itself. */
static void cmd_fault(const char *args)
{
    if (kstrcmp(args, "div0") == 0)
        __asm__ volatile ("xor %%edx, %%edx; mov $42, %%eax; xor %%ecx, %%ecx; div %%ecx"
                          ::: "eax", "ecx", "edx", "cc");           /* #DE: fault */
    else if (kstrcmp(args, "ud") == 0)
        __asm__ volatile ("ud2");                                   /* #UD: fault */
    else if (kstrcmp(args, "gp") == 0)
        __asm__ volatile ("mov $0x38, %%ax; mov %%ax, %%ds" ::: "eax"); /* selector past the GDT: #GP */
    else if (kstrcmp(args, "bp") == 0)
    {
        __asm__ volatile ("int3");                                  /* #BP: trap, resumes */
        printk("resumed after int3\n");
    }
    else if (kstrcmp(args, "of") == 0)
    {
        __asm__ volatile ("mov $0x7fffffff, %%eax; add $1, %%eax; into" ::: "eax", "cc"); /* #OF: trap */
        printk("resumed after into\n");
    }
    else
        print_error("usage: fault div0 | ud | gp (fault, stops)   fault bp | of (trap, resumes)\n");
}

static void cmd_reboot(const char *args)
{
    (void)args;
    printk("Rebooting...\n");
    /* wait until the 8042 input buffer is empty (status bit 1), then pulse the CPU reset line */
    while (inb(KBD_STATUS_PORT) & 0x02)
        ;
    outb(KBD_STATUS_PORT, KBD_CMD_RESET_CPU);
    halt_forever();     /* not reached if the reset worked */
}

static void cmd_halt(const char *args)
{
    (void)args;
    printk("System halted. You can close the window.\n");
    halt_forever();
}

static void cmd_shutdown(const char *args)
{
    (void)args;
    printk("Shutting down...\n");
    outw(QEMU_SHUTDOWN_PORT, QEMU_SHUTDOWN_VALUE);
    /* only reached on a machine without this port (real hardware needs ACPI) */
    printk("shutdown: not supported here, halting instead\n");
    halt_forever();
}

static const struct shell_command g_commands[] = {
    { "help",     "list the commands",                   cmd_help },
    { "clear",    "clear the current screen",            cmd_clear },
    { "echo",     "echo <text>: print the text",          cmd_echo },
    { "gdt",      "print the GDT and segment registers", cmd_gdt },
    { "stack",    "print the kernel stack",              cmd_stack },
    { "idt",      "IDT gates and interrupt counts",      cmd_idt },
    { "uptime",   "time since boot",                     cmd_uptime },
    { "int",      "int <n>: software interrupt",         cmd_int },
    { "fault",    "fault div0|ud|gp|bp|of: exception",   cmd_fault },
    { "reboot",   "restart the machine",                 cmd_reboot },
    { "halt",     "stop the CPU",                        cmd_halt },
    { "shutdown", "power off (QEMU)",                    cmd_shutdown },
};

#define COMMAND_COUNT (sizeof(g_commands) / sizeof(g_commands[0]))

static void cmd_help(const char *args)
{
    (void)args;
    printk("Commands:\n");
    for (size_t i = 0; i < COMMAND_COUNT; i++)
        printk("  %-10s %s\n", g_commands[i].name, g_commands[i].help);
    printk("F1-F4: switch screen\n");
}

/* ------------------------------------------------------------ execution -- */

static void execute(char *line)
{
    char    *name;
    char    *args;
    char    *end = line + kstrlen(line);

    while (*line == ' ')
        line++;
    /* spaces at the end are not part of the arguments: "int 3 " means "int 3" */
    while (end > line && end[-1] == ' ')
        end--;
    *end = '\0';
    if (*line == '\0')
        return;

    /* split "name args": name ends at the first space, args start after the spaces */
    name = line;
    args = line;
    while (*args && *args != ' ')
        args++;
    if (*args)
    {
        *args++ = '\0';
        while (*args == ' ')
            args++;
    }

    for (size_t i = 0; i < COMMAND_COUNT; i++)
    {
        if (kstrcmp(name, g_commands[i].name) == 0)
        {
            g_commands[i].run(args);
            return;
        }
    }
    vga_set_color(VGA_COLOR_LIGHT_RED, VGA_COLOR_BLACK);
    printk("%s: command not found (type 'help')", name);
    /* reset the color BEFORE the newline: if this newline scrolls the screen,
       scroll() blanks the incoming row with the current color, and the cursor
       parked on that blank row would otherwise inherit the red foreground */
    vga_set_color(VGA_COLOR_LIGHT_GREY, VGA_COLOR_BLACK);
    printk("\n");
}

void shell_init(void)
{
    size_t current = vga_active_screen();

    kmemset(g_lines, 0, sizeof(g_lines));
    /* every screen gets its own prompt */
    for (size_t screen = 0; screen < VGA_NUM_SCREENS; screen++)
    {
        vga_switch_screen(screen);
        print_prompt();
    }
    vga_switch_screen(current);
}

void shell_handle_char(char c)
{
    struct shell_line *line = &g_lines[vga_active_screen()];

    if (c == '\n')
    {
        vga_putchar('\n');
        line->buf[line->len] = '\0';
        execute(line->buf);
        line->len = 0;
        print_prompt();
    }
    else if (c == '\b')
    {
        if (line->len > 0)      /* never erase the prompt */
        {
            line->len--;
            vga_putchar('\b');
        }
    }
    else if (c >= ' ' && c <= '~' && line->len < LINE_MAX)
    {
        line->buf[line->len++] = c;
        vga_putchar(c);
    }
    /* other characters (Tab, ...) and characters past LINE_MAX are ignored */
}
