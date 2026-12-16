#include <stdint.h>

#if defined(__GNUC__) || defined(__clang__)
#define USED __attribute__((used))
#define SECTION(x) __attribute__((section(x)))
#else
#define USED
#define SECTION(x)
#endif

/*
 * Limine base revision request.
 * This kernel is our own freestanding code; Limine is only the bootloader.
 */
USED SECTION(".limine_requests")
static volatile uint64_t limine_base_revision[3] = {
    0xf9562b2d5c95a6c8,
    0x6a7b384944536bdc,
    3
};

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static void serial_init(void) {
    outb(0x3F9, 0x00);
    outb(0x3FB, 0x80);
    outb(0x3F8, 0x03);
    outb(0x3F9, 0x00);
    outb(0x3FB, 0x03);
    outb(0x3FA, 0xC7);
    outb(0x3FC, 0x0B);
}

static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void serial_write(const char *s) {
    while (*s) {
        while ((inb(0x3FD) & 0x20) == 0) {
            /* Wait for the UART transmit buffer. */
        }
        outb(0x3F8, (uint8_t)*s++);
    }
}

__attribute__((noreturn))
void kmain(void) {
    serial_init();
    serial_write("\r\n");
    serial_write("========================================\r\n");
    serial_write("             infinitOS kernel           \r\n");
    serial_write("========================================\r\n");
    serial_write("Booted: freestanding infinitOS x86_64\r\n");
    serial_write("Kernel status: early prototype\r\n");
    serial_write("Linux kernel: not used\r\n");
    serial_write("Next: memory, interrupts, scheduler, sandbox\r\n");

    for (;;) {
        __asm__ volatile ("cli; hlt");
    }
}
