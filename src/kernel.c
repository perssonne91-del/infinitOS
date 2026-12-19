#include <stdint.h>
#include <stddef.h>
#include "apps/terminal.h"
#include "mm/pmm.h"
#include "mm/vmm.h"

#define USED __attribute__((used))
#define SECTION(x) __attribute__((section(x)))

struct limine_framebuffer {
    void *address;
    uint64_t width, height, pitch;
    uint16_t bpp;
    uint8_t memory_model;
    uint8_t red_mask_size, red_mask_shift;
    uint8_t green_mask_size, green_mask_shift;
    uint8_t blue_mask_size, blue_mask_shift;
    uint8_t unused[7];
    uint64_t edid_size;
    void *edid;
    uint64_t mode_count;
    void *modes;
};
struct limine_framebuffer_response {
    uint64_t revision, framebuffer_count;
    struct limine_framebuffer **framebuffers;
};
struct limine_framebuffer_request {
    uint64_t id[4];
    uint64_t revision;
    struct limine_framebuffer_response *response;
};

USED SECTION(".limine_requests_start")
static volatile uint64_t requests_start[4] = {
    0xf6b8f4b39de7d1ae, 0xfab91a6940fcb9cf,
    0x785c6ed015d3e316, 0x181e920a7852b9d9
};
USED SECTION(".limine_requests")
static volatile uint64_t limine_base_revision[3] = {
    0xf9562b2d5c95a6c8, 0x6a7b384944536bdc, 3
};
USED SECTION(".limine_requests")
static volatile struct limine_framebuffer_request framebuffer_request = {
    .id = { 0xc7b1dd30df4c8b88, 0x0a82e883a194f07b,
            0x9d5827dcd881dd75, 0xa3148604f6fab11b },
    .revision = 0,
    .response = NULL
};
USED SECTION(".limine_requests_end")
static volatile uint64_t requests_end[2] = {
    0xadc0e0531bb10d03, 0x9572709f31764c62
};


struct limine_memmap_entry { uint64_t base, length, type; };
struct limine_memmap_response { uint64_t revision, entry_count; struct limine_memmap_entry **entries; };
struct limine_memmap_request { uint64_t id[4]; uint64_t revision; struct limine_memmap_response *response; };
struct limine_hhdm_response { uint64_t revision, offset; };
struct limine_hhdm_request { uint64_t id[4]; uint64_t revision; struct limine_hhdm_response *response; };
USED SECTION(".limine_requests")
static volatile struct limine_memmap_request memmap_request = {
    .id={0xc7b1dd30df4c8b88,0x0a82e883a194f07b,0x67cf3d9d378a806f,0xe304acdfc50c3c62}, .revision=0, .response=NULL
};
USED SECTION(".limine_requests")
static volatile struct limine_hhdm_request hhdm_request = {
    .id={0xc7b1dd30df4c8b88,0x0a82e883a194f07b,0x48dcf1cb8ad2b852,0x63984e959a98244b}, .revision=0, .response=NULL
};
static pmm_region boot_regions[128];
static vmm_space initial_user_space;

static inline void outb(uint16_t port, uint8_t value) {
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}
static inline uint8_t inb(uint16_t port) {
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}
static void serial_init(void) {
    outb(0x3F9, 0x00); outb(0x3FB, 0x80);
    outb(0x3F8, 0x03); outb(0x3F9, 0x00);
    outb(0x3FB, 0x03); outb(0x3FA, 0xC7);
    outb(0x3FC, 0x0B);
}
static void serial_write(const char *s) {
    while (*s) {
        while ((inb(0x3FD) & 0x20) == 0) { }
        outb(0x3F8, (uint8_t)*s++);
    }
}

static struct limine_framebuffer *fb;
static uint32_t back_buffer[1920u*1080u];
static uint32_t *draw_target;
static uint64_t animation_ms;
static int timer_ready;

static uint32_t blend_color(uint32_t destination, uint32_t source) {
    uint32_t alpha = source >> 24;
    if (alpha == 0) return destination & 0x00ffffffu;
    if (alpha == 255) return source & 0x00ffffffu;
    uint32_t inverse = 255u - alpha;
    uint32_t r = (((source >> 16) & 0xffu) * alpha + ((destination >> 16) & 0xffu) * inverse) / 255u;
    uint32_t g = (((source >> 8) & 0xffu) * alpha + ((destination >> 8) & 0xffu) * inverse) / 255u;
    uint32_t b = ((source & 0xffu) * alpha + (destination & 0xffu) * inverse) / 255u;
    return (r << 16) | (g << 8) | b;
}
static volatile uint32_t *pixel_address(uint64_t x, uint64_t y) {
    if (draw_target) return draw_target+y*fb->width+x;
    return (volatile uint32_t *)((uintptr_t)fb->address+y*fb->pitch+x*4);
}
static void pixel(uint64_t x, uint64_t y, uint32_t c) {
    if (!fb || x >= fb->width || y >= fb->height || fb->bpp != 32) return;
    *pixel_address(x, y) = c;
}
static void pixel_blend(uint64_t x, uint64_t y, uint32_t c) {
    if (!fb || x >= fb->width || y >= fb->height || fb->bpp != 32) return;
    volatile uint32_t *target = pixel_address(x, y);
    *target = blend_color(*target, c);
}
static void present_frame(void) {
    if (!fb || !draw_target) return;
    for (uint64_t y=0;y<fb->height;y++) {
        volatile uint32_t *destination = (volatile uint32_t *)((uintptr_t)fb->address+y*fb->pitch);
        const uint32_t *source = draw_target+y*fb->width;
        for (uint64_t x=0;x<fb->width;x++) destination[x] = source[x];
    }
}
static void rect(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t c) {
    if (!fb) return;
    if (x >= fb->width || y >= fb->height) return;
    if (w > fb->width - x) w = fb->width - x;
    if (h > fb->height - y) h = fb->height - y;
    for (uint64_t yy = y; yy < y + h; yy++)
        for (uint64_t xx = x; xx < x + w; xx++) pixel(xx, yy, c);
}
static void rect_blend(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t c) {
    if (!fb) return;
    if (x >= fb->width || y >= fb->height) return;
    if (w > fb->width - x) w = fb->width - x;
    if (h > fb->height - y) h = fb->height - y;
    for (uint64_t yy = y; yy < y + h; yy++)
        for (uint64_t xx = x; xx < x + w; xx++) pixel_blend(xx, yy, c);
}
static void rounded_rect_ex(uint64_t x, uint64_t y, uint64_t w, uint64_t h,
                            uint64_t r, uint32_t c, int blend) {
    if (!w || !h) return;
    if (r * 2 > w) r = w / 2;
    if (r * 2 > h) r = h / 2;
    for (uint64_t yy = 0; yy < h; yy++) {
        for (uint64_t xx = 0; xx < w; xx++) {
            uint64_t left = xx < r ? r - xx : 0;
            uint64_t right = xx >= w - r ? xx - (w - r) + 1 : 0;
            uint64_t top = yy < r ? r - yy : 0;
            uint64_t bottom = yy >= h - r ? yy - (h - r) + 1 : 0;
            uint64_t dx = left > right ? left : right;
            uint64_t dy = top > bottom ? top : bottom;
            if (dx * dx + dy * dy > r * r) continue;
            if (blend) pixel_blend(x + xx, y + yy, c);
            else pixel(x + xx, y + yy, c);
        }
    }
}
static void rounded_rect(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t r, uint32_t c) {
    rounded_rect_ex(x, y, w, h, r, c, 0);
}
static void rounded_rect_blend(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t r, uint32_t c) {
    rounded_rect_ex(x, y, w, h, r, c, 1);
}
static void circle(uint64_t cx, uint64_t cy, uint64_t r, uint32_t c) {
    for (int64_t y = -(int64_t)r; y <= (int64_t)r; y++)
        for (int64_t x = -(int64_t)r; x <= (int64_t)r; x++)
            if (x*x + y*y <= (int64_t)(r*r))
                pixel((uint64_t)((int64_t)cx+x), (uint64_t)((int64_t)cy+y), c);
}
static void circle_blend(int64_t cx, int64_t cy, int64_t r, uint32_t c) {
    for (int64_t y = -r; y <= r; y++)
        for (int64_t x = -r; x <= r; x++)
            if (x*x + y*y <= r*r)
                pixel_blend((uint64_t)(cx+x), (uint64_t)(cy+y), c);
}
static void ring(int64_t cx, int64_t cy, int64_t r, int64_t thickness, uint32_t c) {
    int64_t inner = r - thickness;
    if (inner < 0) inner = 0;
    for (int64_t y = -r; y <= r; y++) {
        for (int64_t x = -r; x <= r; x++) {
            int64_t distance2 = x*x + y*y;
            if (distance2 <= r*r && distance2 >= inner*inner)
                pixel((uint64_t)(cx+x), (uint64_t)(cy+y), c);
        }
    }
}
static void line(int64_t x0, int64_t y0, int64_t x1, int64_t y1, uint32_t c) {
    int64_t dx = x1 >= x0 ? x1-x0 : x0-x1;
    int64_t dy = y1 >= y0 ? y1-y0 : y0-y1;
    int64_t sx = x0 < x1 ? 1 : -1;
    int64_t sy = y0 < y1 ? 1 : -1;
    int64_t error = dx-dy;
    for (;;) {
        pixel((uint64_t)x0, (uint64_t)y0, c);
        if (x0 == x1 && y0 == y1) break;
        int64_t twice = error * 2;
        if (twice > -dy) { error -= dy; x0 += sx; }
        if (twice < dx) { error += dx; y0 += sy; }
    }
}
static void glass_panel(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint64_t r, int dark) {
    if (w < 4 || h < 4) return;
    rounded_rect_blend(x+4, y+7, w, h, r, 0x30000000);
    rounded_rect_blend(x, y, w, h, r, dark ? 0x28101c33 : 0x30ffffff);
    rounded_rect_blend(x+1, y+1, w-2, h-2, r > 0 ? r-1 : 0,
                       dark ? 0x58101c33 : 0x38eaf4ff);
    rect_blend(x+r, y+1, w > 2*r ? w-2*r : 1, 1, 0x60ffffff);
}
static uint32_t triangle_wave(uint32_t value, uint32_t period) {
    uint32_t cycle = value % (period * 2);
    return cycle < period ? cycle : period * 2 - cycle;
}
static void infinit_mark(int64_t cx, int64_t cy, int64_t r, uint32_t c) {
    int64_t thickness = r / 4;
    if (thickness < 1) thickness = 1;
    ring(cx-r/2, cy, r/2, thickness, c);
    ring(cx+r/2, cy, r/2, thickness, c);
}
static void shield(int64_t cx, int64_t cy, int64_t r, uint32_t outer, uint32_t inner) {
    for (int64_t y = -r; y <= r; y++) {
        int64_t half = r;
        if (y > -r/4) half = r * (r-y) / (r + r/4);
        if (half < 0) half = 0;
        rect((uint64_t)(cx-half), (uint64_t)(cy+y), (uint64_t)(half*2+1), 1, outer);
    }
    for (int64_t y = -r+2; y <= r-2; y++) {
        int64_t half = r-2;
        if (y > -r/4) half = (r-2) * (r-y) / (r + r/4);
        if (half < 0) half = 0;
        rect((uint64_t)(cx-half), (uint64_t)(cy+y), (uint64_t)(half*2+1), 1, inner);
    }
}
static uint32_t tsc_ticks_per_ms;
static uint64_t tsc_start;
static uint64_t tsc_last;
static uint64_t read_tsc(void) {
    uint32_t low, high;
    __asm__ volatile ("rdtsc" : "=a"(low), "=d"(high));
    return ((uint64_t)high<<32)|low;
}
static uint64_t divide_u64_u32(uint64_t numerator, uint32_t denominator) {
    uint64_t quotient = 0;
    uint32_t remainder = 0;
    for (int bit=63;bit>=0;bit--) {
        remainder = (remainder<<1)|(uint32_t)((numerator>>bit)&1u);
        if (remainder >= denominator) {
            remainder -= denominator;
            quotient |= (uint64_t)1<<bit;
        }
    }
    return quotient;
}
static void cpuid_read(uint32_t leaf, uint32_t *a, uint32_t *b, uint32_t *c, uint32_t *d) {
    __asm__ volatile ("cpuid"
                      : "=a"(*a), "=b"(*b), "=c"(*c), "=d"(*d)
                      : "a"(leaf), "c"(0));
}
struct rtc_datetime {
    uint32_t year;
    uint8_t month, day, hour, minute, second;
};
static struct rtc_datetime rtc_now;
static uint64_t rtc_last_second = UINT64_MAX;
static int rtc_valid;
static uint8_t cmos_read(uint8_t reg) {
    outb(0x70, 0x80u|(reg&0x7fu));
    return inb(0x71);
}
static uint8_t bcd_to_bin(uint8_t value) {
    return (uint8_t)((value>>4)*10u+(value&0x0fu));
}
static int rtc_read(struct rtc_datetime *out) {
    for (unsigned attempt=0;attempt<4;attempt++) {
        unsigned guard = 0;
        while (cmos_read(0x0a)&0x80u) {
            if (++guard>100000u) return 0;
        }
        uint8_t status_b = cmos_read(0x0b);
        int twelve_hour = !(status_b&0x02u);
        uint8_t raw_hour = cmos_read(0x04);
        int pm = twelve_hour && (raw_hour&0x20u);
        uint8_t hour_value = twelve_hour ? (raw_hour&0x1fu) : raw_hour;
        struct rtc_datetime value;
        value.second = cmos_read(0x00);
        value.minute = cmos_read(0x02);
        value.hour = hour_value;
        value.day = cmos_read(0x07);
        value.month = cmos_read(0x08);
        value.year = cmos_read(0x09);
        guard = 0;
        while (cmos_read(0x0a)&0x80u) {
            if (++guard>100000u) return 0;
        }
        if (cmos_read(0x0a)&0x80u) continue;
        if (!(status_b&0x04u)) {
            value.second = bcd_to_bin(value.second);
            value.minute = bcd_to_bin(value.minute);
            value.hour = bcd_to_bin(value.hour);
            value.day = bcd_to_bin(value.day);
            value.month = bcd_to_bin(value.month);
            value.year = bcd_to_bin((uint8_t)value.year);
        }
        if (twelve_hour) {
            value.hour %= 12;
            if (pm) value.hour += 12;
        }
        value.year += 2000u;
        if (!value.month || value.month>12 || !value.day || value.day>31 ||
            value.hour>23 || value.minute>59 || value.second>59) continue;
        *out = value;
        return 1;
    }
    return 0;
}
static void rtc_update(int force) {
    uint64_t second = animation_ms/1000;
    if (!force && second==rtc_last_second) return;
    struct rtc_datetime value;
    if (rtc_read(&value)) {
        rtc_now = value;
        rtc_valid = 1;
        rtc_last_second = second;
    }
}
static void timer_init(void) {
    uint32_t a, b, c, d;
    tsc_ticks_per_ms = 0;
    cpuid_read(0x15,&a,&b,&c,&d);
    if (a && b && c) {
        uint64_t numerator = (uint64_t)c*b;
        uint32_t denominator = a*1000u;
        if (denominator) tsc_ticks_per_ms = (uint32_t)divide_u64_u32(numerator,denominator);
    }
    if (!tsc_ticks_per_ms) {
        cpuid_read(0x16,&a,&b,&c,&d);
        if (a) tsc_ticks_per_ms = a*1000u;
    }
    if (!tsc_ticks_per_ms) tsc_ticks_per_ms = 1000000;
    tsc_start = read_tsc();
    tsc_last = tsc_start;
    animation_ms = 0;
    timer_ready = 1;
    rtc_update(1);
}
static void timer_poll(void) {
    if (!timer_ready) return;
    uint64_t now = read_tsc();
    if (now-tsc_last < tsc_ticks_per_ms) return;
    tsc_last = now;
    animation_ms = divide_u64_u32(now-tsc_start,tsc_ticks_per_ms);
    rtc_update(0);
}

/* Compact 5x7 uppercase bitmap font for the first desktop prototype. */
static const uint8_t *glyph(char ch) {
    static const uint8_t blank[5]={0,0,0,0,0};
    static const uint8_t A[5]={0x7e,0x11,0x11,0x11,0x7e},B[5]={0x7f,0x49,0x49,0x49,0x36};
    static const uint8_t C[5]={0x3e,0x41,0x41,0x41,0x22},D[5]={0x7f,0x41,0x41,0x22,0x1c};
    static const uint8_t E[5]={0x7f,0x49,0x49,0x49,0x41},F[5]={0x7f,0x09,0x09,0x09,0x01};
    static const uint8_t G[5]={0x3e,0x41,0x49,0x49,0x7a},H[5]={0x7f,0x08,0x08,0x08,0x7f};
    static const uint8_t I[5]={0x00,0x41,0x7f,0x41,0x00},J[5]={0x20,0x40,0x41,0x3f,0x01};
    static const uint8_t K[5]={0x7f,0x08,0x14,0x22,0x41},L[5]={0x7f,0x40,0x40,0x40,0x40};
    static const uint8_t M[5]={0x7f,0x02,0x0c,0x02,0x7f},N[5]={0x7f,0x04,0x08,0x10,0x7f};
    static const uint8_t O[5]={0x3e,0x41,0x41,0x41,0x3e},P[5]={0x7f,0x09,0x09,0x09,0x06};
    static const uint8_t Q[5]={0x3e,0x41,0x51,0x21,0x5e},R[5]={0x7f,0x09,0x19,0x29,0x46};
    static const uint8_t S[5]={0x46,0x49,0x49,0x49,0x31},T[5]={0x01,0x01,0x7f,0x01,0x01};
    static const uint8_t U[5]={0x3f,0x40,0x40,0x40,0x3f},V[5]={0x1f,0x20,0x40,0x20,0x1f};
    static const uint8_t W[5]={0x3f,0x40,0x38,0x40,0x3f},X[5]={0x63,0x14,0x08,0x14,0x63};
    static const uint8_t Y[5]={0x07,0x08,0x70,0x08,0x07},Z[5]={0x61,0x51,0x49,0x45,0x43};
    static const uint8_t n0[5]={0x3e,0x51,0x49,0x45,0x3e},n1[5]={0,0x42,0x7f,0x40,0};
    static const uint8_t n2[5]={0x62,0x51,0x49,0x49,0x46},n3[5]={0x22,0x49,0x49,0x49,0x36};
    static const uint8_t n4[5]={0x18,0x14,0x12,0x7f,0x10},n5[5]={0x2f,0x49,0x49,0x49,0x31};
    static const uint8_t n6[5]={0x3e,0x49,0x49,0x49,0x32},n7[5]={0x01,0x71,0x09,0x05,0x03};
    static const uint8_t n8[5]={0x36,0x49,0x49,0x49,0x36},n9[5]={0x26,0x49,0x49,0x49,0x3e};
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    switch(ch) {
case 'A':return A; case 'B':return B; case 'C':return C; case 'D':return D;
        case 'E':return E; case 'F':return F; case 'G':return G; case 'H':return H;
        case 'I':return I; case 'J':return J; case 'K':return K; case 'L':return L;
        case 'M':return M; case 'N':return N; case 'O':return O; case 'P':return P;
        case 'Q':return Q; case 'R':return R; case 'S':return S; case 'T':return T;
        case 'U':return U; case 'V':return V; case 'W':return W; case 'X':return X;
        case 'Y':return Y; case 'Z':return Z;
        case '0':return n0;case '1':return n1;case '2':return n2;case '3':return n3;case '4':return n4;
        case '5':return n5;case '6':return n6;case '7':return n7;case '8':return n8;case '9':return n9;
        case '-': { static const uint8_t g[5]={8,8,8,8,8}; return g; }
        case ':': { static const uint8_t g[5]={0,0x24,0x24,0x24,0}; return g; }
        case '/': { static const uint8_t g[5]={0x01,0x02,0x04,0x08,0x10}; return g; }
        case '>': { static const uint8_t g[5]={0x10,0x08,0x04,0x08,0x10}; return g; }
        case '_': { static const uint8_t g[5]={0,0,0,0,0x1f}; return g; }
        case '.': { static const uint8_t g[5]={0,0x60,0x60,0,0}; return g; }
        default:return blank;
    }
}
static void text_n(uint64_t x,uint64_t y,const char *s,uint32_t color,uint64_t scale,uint64_t max_chars) {
    while (*s && max_chars) {
        const uint8_t *g=glyph(*s++);
        for (uint64_t col=0;col<5;col++)
            for (uint64_t row=0;row<7;row++)
                if (g[col] & (1u<<row)) rect(x+col*scale,y+row*scale,scale,scale,color);
        x += 6*scale;
        max_chars--;
    }
}
static void text(uint64_t x,uint64_t y,const char *s,uint32_t color,uint64_t scale) {
    text_n(x,y,s,color,scale,UINT64_MAX);
}
static int mouse_x = -1, mouse_y = -1;
static uint64_t dock_pulse_ms;

static void welcome_layout(uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h) {
    uint64_t fw = fb->width, fh = fb->height;
    uint64_t available = fh > 136 ? fh-136 : fh;
    *w = fw*2/3;
    if (*w < 300) {
        *x = 12;
        *w = fw > 24 ? fw-24 : fw;
    } else {
        *x = (fw-*w)/2;
    }
    *h = fh*3/4;
    if (*h > available || *h < 120) *h = available;
    *y = 54+(available-*h)/2;
}
static void tile_layout(int index, uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h) {
    uint64_t px, py, pw, ph;
    welcome_layout(&px, &py, &pw, &ph);
    uint64_t gap = 10;
    *w = (pw-40-gap*2)/3;
    *h = 58;
    uint64_t gridw = *w*3+gap*2;
    uint64_t startx = px+(pw > gridw ? (pw-gridw)/2 : 20);
    uint64_t starty = py+ph-3*(*h)-2*gap-18;
    if (starty < py+92) starty = py+92;
    *x = startx+(uint64_t)(index%3)*(*w+gap);
    *y = starty+(uint64_t)(index/3)*(*h+gap);
}
static void dock_layout(uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h) {
    uint64_t fw = fb->width, fh = fb->height;
    *w = fw < 460 ? (fw > 24 ? fw-24 : fw) : 420;
    *h = 64;
    *x = (fw-*w)/2;
    *y = fh > *h+16 ? fh-*h-14 : 0;
}
static void dock_icon_layout(int index, uint64_t *x, uint64_t *y, uint64_t *size) {
    uint64_t dx, dy, dw, dh;
    dock_layout(&dx, &dy, &dw, &dh);
    uint64_t center = dx+dw/10+(uint64_t)index*(dw/5);
    *size = 44;
    if (mouse_x >= 0) {
        int64_t distance = (int64_t)center-mouse_x;
        if (distance < 0) distance = -distance;
        if (distance < 70) *size += (uint64_t)(70-distance)*8/70;
    }
    uint64_t elapsed = animation_ms-dock_pulse_ms;
    uint64_t bounce = elapsed < 240 ? (240-elapsed)*6/240 : 0;
    *x = center-*size/2;
    *y = dy+(dh-*size)/2-bounce;
}
static void format_datetime(char out[20]) {
    uint32_t year = rtc_now.year;
    out[0] = (char)('0'+(year/1000)%10);
    out[1] = (char)('0'+(year/100)%10);
    out[2] = (char)('0'+(year/10)%10);
    out[3] = (char)('0'+year%10);
    out[4] = '-';
    out[5] = (char)('0'+rtc_now.month/10);
    out[6] = (char)('0'+rtc_now.month%10);
    out[7] = '-';
    out[8] = (char)('0'+rtc_now.day/10);
    out[9] = (char)('0'+rtc_now.day%10);
    out[10] = ' ';
    out[11] = (char)('0'+rtc_now.hour/10);
    out[12] = (char)('0'+rtc_now.hour%10);
    out[13] = ':';
    out[14] = (char)('0'+rtc_now.minute/10);
    out[15] = (char)('0'+rtc_now.minute%10);
    out[16] = ':';
    out[17] = (char)('0'+rtc_now.second/10);
    out[18] = (char)('0'+rtc_now.second%10);
    out[19] = 0;
}
static void app_icon(uint64_t x, uint64_t y, uint64_t size, int app) {
    uint32_t colors[9] = {
        0xff4b9fe0, 0xff37a9d8, 0xff2d4059, 0xff7c8ca8, 0xff3d91d0,
        0xff7b68c8, 0xffc34c86, 0xff84a96b, 0xffc47a45
    };
    if (app < 0 || app > 8) app = 0;
    int64_t cx = (int64_t)(x+size/2), cy = (int64_t)(y+size/2);
    int64_t r = (int64_t)(size*3/8);
    int64_t thickness = r/4;
    if (thickness < 1) thickness = 1;
    rounded_rect(x, y, size, size, size/4, colors[app]);
    rect_blend(x+3, y+2, size-6, 2, 0x60ffffff);
    uint32_t white = 0xffffffffu;
    if (app == 0) {
        ring(cx, cy, r, thickness, white);
        line(cx-r, cy, cx+r, cy, white);
        ring(cx, cy, r/2, thickness, white);
    } else if (app == 1) {
        rounded_rect((uint64_t)(cx-r), (uint64_t)(cy-r/2), (uint64_t)(2*r), (uint64_t)(r*3/2), (uint64_t)(r/4), white);
        ring(cx, cy-r/2, r/2, thickness, white);
        circle((uint64_t)cx, (uint64_t)(cy+r/4), (uint64_t)(r/5), colors[app]);
    } else if (app == 2) {
        rounded_rect((uint64_t)(cx-r), (uint64_t)(cy-r), (uint64_t)(2*r), (uint64_t)(2*r), (uint64_t)(r/4), 0xff101c33);
        line(cx-r/2, cy-r/3, cx, cy, white);
        line(cx, cy, cx-r/2, cy+r/3, white);
        line(cx+r/4, cy+r/3, cx+r/2, cy+r/3, white);
    } else if (app == 3) {
        static const int directions[8][2] = {{1,0},{1,1},{0,1},{-1,1},{-1,0},{-1,-1},{0,-1},{1,-1}};
        ring(cx, cy, r*2/3, thickness, white);
        for (int i=0;i<8;i++)
            line(cx+(int64_t)directions[i][0]*r*2/3, cy+(int64_t)directions[i][1]*r*2/3,
                 cx+(int64_t)directions[i][0]*r, cy+(int64_t)directions[i][1]*r, white);
        circle((uint64_t)cx, (uint64_t)cy, (uint64_t)(r/3), white);
    } else if (app == 4) {
        rounded_rect((uint64_t)(cx-r), (uint64_t)(cy-r/2), (uint64_t)(2*r), (uint64_t)(r*3/2), (uint64_t)(r/4), white);
        rect((uint64_t)(cx-r), (uint64_t)(cy-r), (uint64_t)r, (uint64_t)(r/3), white);
        rect_blend((uint64_t)(cx-r+3), (uint64_t)(cy-r/2+3), (uint64_t)(2*r-6), 2, 0x60ffffff);
    } else if (app == 5) {
        circle((uint64_t)(cx-r/2), (uint64_t)cy, (uint64_t)(r/2), white);
        circle((uint64_t)(cx+r/2), (uint64_t)cy, (uint64_t)(r/2), 0xff9fd8ff);
        ring(cx, cy, r, thickness, white);
    } else if (app == 6) {
        line(cx+r/3, cy-r, cx+r/3, cy+r/2, white);
        line(cx+r/3, cy-r, cx-r/2, cy-r/2, white);
        circle((uint64_t)(cx-r/2), (uint64_t)(cy+r/2), (uint64_t)(r/3), white);
        circle((uint64_t)(cx+r/3), (uint64_t)(cy+r/2), (uint64_t)(r/3), white);
    } else if (app == 7) {
        rounded_rect((uint64_t)(cx-r), (uint64_t)(cy-r), (uint64_t)(2*r), (uint64_t)(2*r), (uint64_t)(r/4), white);
        for (int row=0;row<3;row++)
            for (int col=0;col<3;col++)
                circle((uint64_t)(cx-r/2+(int64_t)col*r/2), (uint64_t)(cy-r/2+(int64_t)row*r/2),
                       (uint64_t)(r/7), colors[app]);
    } else {
        shield(cx, cy, r, white, colors[app]);
        infinit_mark(cx, cy-r/8, r*3/5, white);
    }
}
static void wallpaper(void) {
    uint64_t w = fb->width, h = fb->height;
    for (uint64_t y=0;y<h;y++) {
        uint32_t r = 24+(uint32_t)(y*42/(h?h:1));
        uint32_t g = 55+(uint32_t)(y*32/(h?h:1));
        uint32_t b = 125+(uint32_t)(y*70/(h?h:1));
        rect(0, y, w, 1, (r<<16)|(g<<8)|b);
    }
    uint32_t phase = (uint32_t)(animation_ms/40);
    int64_t cx1 = (int64_t)(w/2)+(int64_t)triangle_wave(phase, 180)*(int64_t)w/360-(int64_t)w/4;
    int64_t cx2 = (int64_t)(w/2)+(int64_t)triangle_wave(phase+90, 220)*(int64_t)w/440-(int64_t)w/4;
    circle_blend(cx1, (int64_t)(h/3), (int64_t)(h/4), 0x304f7dff);
    circle_blend(cx2, (int64_t)(h*2/3), (int64_t)(h/5), 0x285ac8ff);
    circle_blend((int64_t)(w*3/4), (int64_t)(h/3), (int64_t)(h/7), 0x2085c4f4);
    for (uint64_t y=44;y<h;y+=18) {
        uint64_t shift = (uint32_t)(animation_ms/50+y*3)%(w?w:1);
        rect_blend(shift, y, w/4, 1, 0x18ffffff);
    }
}
static void desktop(void) {
    if (!fb) return;
    uint64_t w=fb->width,h=fb->height;
    wallpaper();
    rect_blend(0, 0, w, 44, 0xa0101c33);
    rect_blend(0, 43, w, 1, 0x40ffffff);
    infinit_mark(24, 22, 10, 0xffffffffu);
    text(44, 14, "INFINITOS", 0xffffffffu, 1);
    if (w>520) {
        text(160, 14, "FILE", 0x00d5e5f5, 1);
        text(200, 14, "EDIT", 0x00d5e5f5, 1);
        text(240, 14, "VIEW", 0x00d5e5f5, 1);
        text(290, 14, "WINDOW", 0x00d5e5f5, 1);
    }
    if (w>700) text(390, 14, "HELP", 0x00d5e5f5, 1);
    if (w>900) {
        text(w-320, 14, "WIFI N/A", 0x00a9b9c9, 1);
        text(w-250, 14, "BT N/A", 0x00a9b9c9, 1);
        text(w-200, 14, "BAT N/A", 0x00a9b9c9, 1);
    }
    if (w>520) {
        if (rtc_valid) {
            char datetime[20];
            format_datetime(datetime);
            text(w-140, 14, datetime, 0xffffffffu, 1);
        } else {
            text(w-100, 14, "RTC N/A", 0x00a9b9c9, 1);
        }
    }
    const int side_apps[5] = {0,1,2,3,8};
    const char *side[5] = {"BROWSER","STORE","TERMINAL","SETTINGS","SECURITY"};
    for (int i=0;i<5;i++) {
        uint64_t sy=64+(uint64_t)i*76;
        app_icon(14, sy, 40, side_apps[i]);
        text(8, sy+46, side[i], 0x00ffffff, 1);
    }
    uint64_t px,py,pw,ph;
    welcome_layout(&px,&py,&pw,&ph);
    glass_panel(px, py, pw, ph, 24, 0);
    infinit_mark((int64_t)(px+38), (int64_t)(py+38), 14, 0xff1d6fa5);
    text(px+66, py+25, "INFINITOS", 0x001c3859, 2);
    text(px+66, py+52, "LIQUID GLASS EDITION", 0x003e6389, 1);
    if (pw>420) text(px+pw-104, py+30, "X64 PREVIEW", 0x003e6389, 1);
    const char *labels[9] = {"BROWSER","STORE","TERMINAL","SETTINGS","FILES","THEME","VIBZ","CALC","SECURITY"};
    for (int i=0;i<9;i++) {
        uint64_t tx,ty,tw,th;
        tile_layout(i,&tx,&ty,&tw,&th);
        rounded_rect_blend(tx+2, ty+3, tw, th, 12, 0x30000000);
        rounded_rect_blend(tx, ty, tw, th, 12, 0x50ffffff);
        rounded_rect_blend(tx+1, ty+1, tw-2, th-2, 11, 0x88ffffff);
        app_icon(tx+12, ty+11, 36, i);
        text(tx+56, ty+25, labels[i], 0x002d4969, 1);
    }
    uint64_t dx,dy,dw,dh;
    dock_layout(&dx,&dy,&dw,&dh);
    glass_panel(dx, dy, dw, dh, 22, 0);
    const int dock_apps[5] = {0,1,2,3,8};
    for (int i=0;i<5;i++) {
        uint64_t ix,iy,is;
        dock_icon_layout(i,&ix,&iy,&is);
        app_icon(ix, iy, is, dock_apps[i]);
        circle(dx+dw/10+(uint64_t)i*(dw/5), dy+dh-5, 2, 0x00587a9c);
    }
    text(12, h>20?h-18:0, "INFINITOS X64", 0x00ffffff, 1);
}

/* Real polling PS/2 keyboard input (set-1 scancodes), with a small built-in
 * recovery/debug terminal. This is deliberately limited to legacy PS/2 input;
 * USB HID and laptop I2C-HID touchpads need separate drivers. */
static int terminal_open;
static int left_shift, right_shift;
static struct terminal_state terminal;
static const char *keymap[2][58] = {
    {
        [2]="1",[3]="2",[4]="3",[5]="4",[6]="5",[7]="6",[8]="7",[9]="8",[10]="9",[11]="0",
        [12]="-",[13]="=",[14]="",[15]="",
        [16]="Q",[17]="W",[18]="E",[19]="R",[20]="T",[21]="Y",[22]="U",[23]="I",[24]="O",[25]="P",
        [26]="[",[27]="]",[28]="",[30]="A",[31]="S",[32]="D",[33]="F",[34]="G",[35]="H",
        [36]="J",[37]="K",[38]="L",[39]=";",[40]="'",[41]="`",
        [43]="\\",[44]="Z",[45]="X",[46]="C",[47]="V",[48]="B",[49]="N",[50]="M",
        [51]=",",[52]=".",[53]="/",[57]=" "
    },
    {
        [2]="!",[3]="@",[4]="#",[5]="$",[6]="%",[7]="^",[8]="&",[9]="*",[10]="(",[11]=")",
        [12]="_",[13]="+",[16]="Q",[17]="W",[18]="E",[19]="R",[20]="T",[21]="Y",[22]="U",[23]="I",[24]="O",[25]="P",
        [26]="{",[27]="}",[30]="A",[31]="S",[32]="D",[33]="F",[34]="G",[35]="H",
        [36]="J",[37]="K",[38]="L",[39]=":",[40]="\"",[41]="~",
        [43]="|",[44]="Z",[45]="X",[46]="C",[47]="V",[48]="B",[49]="N",[50]="M",
        [51]="<",[52]=">",[53]="?",[57]=" "
    }
};

static void desktop_redraw(void);
static void terminal_close_active(void);
static int terminal_app_active(void);

static void terminal_datetime(char date[11], char time[9]) {
    char value[20];
    if (!rtc_valid) {
        date[0] = 'N'; date[1] = '/'; date[2] = 'A'; date[3] = 0;
        time[0] = 'N'; time[1] = '/'; time[2] = 'A'; time[3] = 0;
        return;
    }
    format_datetime(value);
    for (unsigned i = 0; i < 10; i++) date[i] = value[i];
    date[10] = 0;
    for (unsigned i = 0; i < 8; i++) time[i] = value[11+i];
    time[8] = 0;
}
static void terminal_draw(void) {
    if (!fb || !terminal_open || fb->width < 16) return;
    uint64_t w = fb->width > 540 ? 520 : fb->width - 16;
    uint64_t x = (fb->width - w) / 2;
    uint64_t y = 62;
    uint64_t chars = w > 36 ? (w-36)/6 : 1;
    glass_panel(x, y, w, 174, 16, 1);
    rect_blend(x+16, y+1, w-32, 2, 0x60ffffff);
    text(x + 12, y + 12, "INFINITOS TERMINAL", 0x00ffffff, 1);
    text_n(x + 12, y + 34, "HELP ECHO DATE TIME CLEAR EXIT", 0x00a9c5e5, 1, chars);
    text_n(x + 12, y + 62, terminal.output, 0x00dce7f5, 1, chars);
    text(x + 12, y + 94, ">", 0x007b8cff, 1);
    text_n(x + 24, y + 94, terminal.line, 0x00ffffff, 1, chars);
    text_n(x + 12, y + 146, "F1 CLOSE  |  ENTER RUN COMMAND", 0x008fa2bd, 1, chars);
}
static void terminal_command(void) {
    char date[11], time[9];
    terminal_datetime(date, time);
    serial_write("infinitOS terminal command: ");
    serial_write(terminal.line);
    serial_write("\r\n");
    if (terminal_state_execute(&terminal, date, time, rtc_valid)) {
        terminal_close_active();
        return;
    }
    terminal_state_clear_line(&terminal);
    desktop_redraw();
}
static void keyboard_handle(uint8_t sc) {
    if (sc == 0x2a) { left_shift = 1; return; }
    if (sc == 0xaa) { left_shift = 0; return; }
    if (sc == 0x36) { right_shift = 1; return; }
    if (sc == 0xb6) { right_shift = 0; return; }
    if (sc & 0x80) return;
    if (sc == 0x3b) {
        terminal_open = !terminal_open;
        terminal_state_clear_line(&terminal);
        desktop_redraw();
        return;
    }
    if (!terminal_open && !terminal_app_active()) return;
    if (sc == 0x1c) { terminal_command(); return; }
    if (sc == 0x0e) {
        terminal_state_backspace(&terminal);
        desktop_redraw();
        return;
    }
    if (sc < 58 && keymap[left_shift || right_shift][sc] &&
        keymap[left_shift || right_shift][sc][0]) {
        terminal_state_input(&terminal, keymap[left_shift || right_shift][sc][0]);
        desktop_redraw();
    }
}
static void keyboard_poll(void) {
    uint8_t status = inb(0x64);
    if ((status & 1u) && !(status & 0x20u)) keyboard_handle(inb(0x60));
}


/* Polled PS/2 auxiliary-port mouse driver (3-byte packets). */
static int mouse_available;
static uint8_t mouse_packet[3];
static unsigned mouse_packet_index;
static uint8_t mouse_buttons;
static int active_app = -1;
static int window_x = -1, window_y = -1;
static int window_width = -1, window_height = -1;
static int window_minimized, window_maximized;
static int window_restore_x = -1, window_restore_y = -1;
static int window_restore_width = -1, window_restore_height = -1;
static int window_dragging, drag_dx, drag_dy;
static int window_resize_mode;
static int resize_start_mouse_x, resize_start_mouse_y;
static int resize_start_window_x, resize_start_window_y;
static int resize_start_window_width, resize_start_window_height;
static uint64_t window_opened_ms;
static int terminal_app_active(void) {
    return active_app==2 && !window_minimized;
}
static const char *app_names[9] = {
    "INFINIT BROWSER","INFINIT STORE","TERMINAL","SETTINGS","FILES",
    "INFINIT THEME","VIBZ MUSIC","CALCULATOR","INFINIT SECURITY"
};
static void ps2_wait_write(void) { for (unsigned i=0;i<100000;i++) if (!(inb(0x64)&2u)) return; }
static void ps2_wait_read(void) { for (unsigned i=0;i<100000;i++) if (inb(0x64)&1u) return; }
static void mouse_write(uint8_t value) {
    ps2_wait_write(); outb(0x64,0xD4); ps2_wait_write(); outb(0x60,value);
}
static uint8_t mouse_read(void) { ps2_wait_read(); return inb(0x60); }
static void mouse_init(void) {
    ps2_wait_write(); outb(0x64,0xA8); /* enable auxiliary port */
    ps2_wait_write(); outb(0x64,0x20);
    uint8_t cfg=mouse_read();
    ps2_wait_write(); outb(0x64,0x60); ps2_wait_write(); outb(0x60,(uint8_t)(cfg|2u));
    mouse_write(0xF4);
    if (mouse_read()==0xFA) {
        mouse_available=1;
        mouse_x=(int)(fb?fb->width/2:320);
        mouse_y=(int)(fb?fb->height/2:240);
    }
}
static void window_layout(uint64_t *x, uint64_t *y, uint64_t *w, uint64_t *h) {
    uint64_t fw = fb->width, fh = fb->height;
    uint64_t top = fh > 44 ? 44 : 0;
    uint64_t default_w = fw > 560 ? 520 : (fw > 24 ? fw-24 : fw);
    uint64_t default_h = fh > 360 ? 270 : (fh > 100 ? fh-100 : fh);
    if (window_maximized) {
        *x = 0;
        *y = top;
        *w = fw;
        *h = fh > top ? fh-top : 1;
        return;
    }
    *w = window_width > 0 ? (uint64_t)window_width : default_w;
    *h = window_height > 0 ? (uint64_t)window_height : default_h;
    if (*w > fw) *w = fw ? fw : 1;
    if (*h > fh) *h = fh ? fh : 1;
    *x = window_x >= 0 ? (uint64_t)window_x : (fw-*w)/2;
    *y = window_y >= 0 ? (uint64_t)window_y : (fh-*h)/2;
    uint64_t elapsed = animation_ms-window_opened_ms;
    if (!window_dragging && !window_resize_mode && elapsed<180)
        *y+=(180-elapsed)*24/180;
    if (*x+*w>fw) *x=fw>*w?fw-*w:0;
    if (*y+*h>fh) *y=fh>*h?fh-*h:0;
    if (*y<top) *y=top;
}
static void window_materialize(void) {
    uint64_t x, y, w, h;
    window_layout(&x,&y,&w,&h);
    window_x=(int)x; window_y=(int)y;
    window_width=(int)w; window_height=(int)h;
}
static void window_reset_geometry(void) {
    window_x=-1; window_y=-1; window_width=-1; window_height=-1;
    window_minimized=0; window_maximized=0;
    window_restore_x=-1; window_restore_y=-1;
    window_restore_width=-1; window_restore_height=-1;
    window_dragging=0; window_resize_mode=0;
}
static void terminal_close_active(void) {
    if (terminal_open) terminal_open=0;
    else if (active_app==2) {
        active_app=-1;
        window_reset_geometry();
    }
    terminal_state_init(&terminal);
    desktop_redraw();
}
static void window_toggle_maximize(void) {
    if (!window_maximized) {
        uint64_t x, y, w, h;
        window_layout(&x,&y,&w,&h);
        window_restore_x=window_x>=0?(int)window_x:(int)x;
        window_restore_y=window_y>=0?(int)window_y:(int)y;
        window_restore_width=window_width>0?(int)window_width:(int)w;
        window_restore_height=window_height>0?(int)window_height:(int)h;
        window_maximized=1;
    } else {
        window_maximized=0;
        if (window_restore_x>=0) window_x=window_restore_x;
        if (window_restore_y>=0) window_y=window_restore_y;
        if (window_restore_width>0) window_width=window_restore_width;
        if (window_restore_height>0) window_height=window_restore_height;
    }
    window_dragging=0;
    window_resize_mode=0;
}
static void window_controls_draw(uint64_t x, uint64_t y, uint64_t w) {
    if (w<100) return;
    uint64_t minimize_x=x+w-82, maximize_x=x+w-56, close_x=x+w-30;
    rounded_rect(minimize_x,y+7,20,20,6,0x00c7def2);
    rounded_rect(maximize_x,y+7,20,20,6,0x00c7def2);
    rounded_rect(close_x,y+7,20,20,6,0x00df6674);
    rect(minimize_x+5,y+16,10,2,0x00213d5a);
    rect(maximize_x+5,y+11,10,1,0x00213d5a);
    rect(maximize_x+5,y+11,1,10,0x00213d5a);
    rect(maximize_x+14,y+11,1,10,0x00213d5a);
    rect(maximize_x+5,y+20,10,1,0x00213d5a);
    line((int64_t)close_x+6,(int64_t)y+12,(int64_t)close_x+14,(int64_t)y+22,0x00ffffff);
    line((int64_t)close_x+14,(int64_t)y+12,(int64_t)close_x+6,(int64_t)y+22,0x00ffffff);
}
static void app_draw(void) {
    if(!fb || active_app<0 || window_minimized) return;
    uint64_t w,h,x,y;
    window_layout(&x,&y,&w,&h);
    glass_panel(x, y, w, h, 16, 0);
    rect_blend(x+1, y+1, w-2, 34, 0xb0d2e3f4);
    rect_blend(x+16, y+33, w-32, 1, 0x50ffffff);
    app_icon(x+10, y+7, 20, active_app);
    text(x+40,y+13,app_names[active_app],0x00213d5a,1);
    window_controls_draw(x,y,w);
    if(active_app!=2 && w>24 && h>50)
        rounded_rect_blend(x+8,y+42,w-16,h-50,12,0xb0ffffff);
    if(active_app==2) {
        if(w<40 || h<70) return;
        uint64_t chars=w>44?(w-44)/6:1;
        rounded_rect(x+10,y+44,w-20,h-54,10,0x001b2738);
        text(x+22,y+56,"INFINITOS TERMINAL",0x00e8f4ff,1);
        if(h>150) {
            text_n(x+22,y+78,"HELP ECHO DATE TIME CLEAR EXIT",0x00a9c5e5,1,chars);
            text_n(x+22,y+104,terminal.output,0x00dce7f5,1,chars);
            text(x+22,y+132,">",0x007b8cff,1);
            text_n(x+34,y+132,terminal.line,0x00ffffff,1,chars);
            text_n(x+22,y+h-22,"PS2 KEYBOARD  ENTER RUN  F1 RECOVERY",0x008fa2bd,1,chars);
        }
    } else if(active_app==7) {
        text(x+22,y+54,"CALCULATOR",0x00213d5a,2);
        rounded_rect(x+20,y+88,w-40,38,8,0x00ffffff);
        text(x+32,y+103,"0",0x00213d5a,2);
        const char *keys[12]={"7","8","9","+","4","5","6","-","1","2","3","="};
        for(int i=0;i<12;i++) {
            uint64_t bx=x+22+(uint64_t)(i%4)*((w-52)/4),by=y+140+(uint64_t)(i/4)*30;
            rounded_rect(bx,by,(w-60)/4,24,6,0x00c7def2);
            text(bx+12,by+8,keys[i],0x00213d5a,1);
        }
        text(x+22,y+h-22,"Calculator layout preview - input engine pending",0x00506d8a,1);
    } else {
        text(x+22,y+58,"LIQUID GLASS",0x00213d5a,2);
        text(x+22,y+91,"This application window is open.",0x003d5c7c,1);
        text(x+22,y+113,"Its full service is not implemented yet.",0x003d5c7c,1);
    }
}
static void cursor_draw(void) {
    if(!fb) return;
    rect((uint64_t)(mouse_x<0?0:mouse_x),(uint64_t)(mouse_y<0?0:mouse_y),2,13,0x00ffffff);
    rect((uint64_t)(mouse_x<0?0:mouse_x),(uint64_t)(mouse_y<0?0:mouse_y),9,2,0x000b1730);
    for(int i=1;i<8;i++) rect((uint64_t)(mouse_x+i),(uint64_t)(mouse_y+i),1,1,0x000b1730);
}
static void desktop_redraw(void) {
    if(!fb) return;
    int buffered = fb->width<=1920 && fb->height<=1080 && fb->bpp==32;
    if(buffered) draw_target=back_buffer;
    desktop();
    if(active_app>=0 && !window_minimized) app_draw();
    if(terminal_open) terminal_draw();
    cursor_draw();
    if(buffered) {
        present_frame();
        draw_target=0;
    }
}
static void open_app(int app) {
    if(app<0 || app>8) return;
    if(active_app==app && window_minimized) {
        window_minimized=0;
        window_opened_ms=animation_ms;
        desktop_redraw();
        return;
    }
    if(app==2 && active_app!=2) terminal_state_init(&terminal);
    active_app=app;
    window_reset_geometry();
    window_opened_ms=animation_ms;
    dock_pulse_ms=animation_ms;
    desktop_redraw();
}
static void mouse_click(void) {
    if(!fb) return;
    if(active_app>=0 && !window_minimized) {
        uint64_t w,h,x,y;
        window_layout(&x,&y,&w,&h);
        int inside=mouse_x>=(int)x && mouse_x<(int)(x+w) &&
                   mouse_y>=(int)y && mouse_y<(int)(y+h);
        if(inside) {
            if(mouse_y<(int)(y+34)) {
                if(w>=100 && mouse_x>=(int)(x+w-82) && mouse_x<(int)(x+w-62)) {
                    window_minimized=1;
                    window_dragging=0;
                    window_resize_mode=0;
                } else if(w>=100 && mouse_x>=(int)(x+w-56) && mouse_x<(int)(x+w-36)) {
                    window_toggle_maximize();
                } else if(w>=100 && mouse_x>=(int)(x+w-30) && mouse_x<(int)(x+w-10)) {
                    active_app=-1;
                    window_reset_geometry();
                } else if(!window_maximized) {
                    window_materialize();
                    window_dragging=1;
                    drag_dx=mouse_x-window_x;
                    drag_dy=mouse_y-window_y;
                }
            } else {
                int right=mouse_x>=(int)(x+w-8) && mouse_x<(int)(x+w);
                int bottom=mouse_y>=(int)(y+h-8) && mouse_y<(int)(y+h);
                if((right || bottom) && w>=100 && h>=80) {
                    window_materialize();
                    window_resize_mode=(right?1:0)|(bottom?2:0);
                    resize_start_mouse_x=mouse_x;
                    resize_start_mouse_y=mouse_y;
                    resize_start_window_x=window_x;
                    resize_start_window_y=window_y;
                    resize_start_window_width=window_width;
                    resize_start_window_height=window_height;
                }
            }
            desktop_redraw();
            return;
        }
    }
    const int side_apps[5] = {0,1,2,3,8};
    for(int i=0;i<5;i++) {
        int sy=64+i*76;
        if(mouse_x>=8 && mouse_x<58 && mouse_y>=sy && mouse_y<sy+62) {
            open_app(side_apps[i]);
            return;
        }
    }
    uint64_t dx,dy,dw,dh;
    dock_layout(&dx,&dy,&dw,&dh);
    const int dock_apps[5] = {0,1,2,3,8};
    for(int i=0;i<5;i++) {
        uint64_t ix,iy,is;
        dock_icon_layout(i,&ix,&iy,&is);
        if(mouse_x>=(int)ix && mouse_x<(int)(ix+is) && mouse_y>=(int)iy && mouse_y<(int)(iy+is)) {
            open_app(dock_apps[i]);
            return;
        }
    }
    for(int i=0;i<9;i++){
        uint64_t tx,ty,tw,th;
        tile_layout(i,&tx,&ty,&tw,&th);
        if(mouse_x>=(int)tx && mouse_x<(int)(tx+tw) && mouse_y>=(int)ty && mouse_y<(int)(ty+th)) {
            open_app(i);
            return;
        }
    }
}
static void mouse_poll(void) {
    if(!mouse_available) return;
    uint8_t status=inb(0x64);
    if(!(status&1u) || !(status&0x20u)) return;
    uint8_t b=inb(0x60);
    if(mouse_packet_index==0 && !(b&0x08u)) return;
    mouse_packet[mouse_packet_index++]=b;
    if(mouse_packet_index<3) return;
    mouse_packet_index=0;
    int dx=(int)(int8_t)mouse_packet[1], dy=(int)(int8_t)mouse_packet[2];
    int nx=mouse_x+dx, ny=mouse_y-dy;
    if(nx<0) nx=0; if(ny<0) ny=0;
    if(fb && nx>=(int)fb->width) nx=(int)fb->width-1;
    if(fb && ny>=(int)fb->height) ny=(int)fb->height-1;
    uint8_t buttons=mouse_packet[0]&7u;
    if(nx!=mouse_x || ny!=mouse_y) {
        mouse_x=nx; mouse_y=ny;
        if(active_app>=0 && !window_minimized && !window_maximized) {
            if(window_dragging) {
                window_x=mouse_x-drag_dx;
                window_y=mouse_y-drag_dy;
                if(window_x<0) window_x=0;
                if(window_y<44) window_y=44;
            }
            if(window_resize_mode) {
                int64_t min_w=280, min_h=180;
                if(fb->width<(uint64_t)min_w) min_w=(int64_t)fb->width;
                if(fb->height<(uint64_t)min_h) min_h=(int64_t)fb->height;
                int64_t max_w=(int64_t)fb->width-resize_start_window_x;
                int64_t max_h=(int64_t)fb->height-resize_start_window_y;
                if(max_w<1) max_w=1;
                if(max_h<1) max_h=1;
                if(min_w>max_w) min_w=max_w;
                if(min_h>max_h) min_h=max_h;
                int64_t new_w=resize_start_window_width+(mouse_x-resize_start_mouse_x);
                int64_t new_h=resize_start_window_height+(mouse_y-resize_start_mouse_y);
                if(window_resize_mode&1) {
                    if(new_w<min_w) new_w=min_w;
                    if(new_w>max_w) new_w=max_w;
                    window_width=(int)new_w;
                }
                if(window_resize_mode&2) {
                    if(new_h<min_h) new_h=min_h;
                    if(new_h>max_h) new_h=max_h;
                    window_height=(int)new_h;
                }
            }
        }
        desktop_redraw();
    }
    if((buttons&1u) && !(mouse_buttons&1u)) mouse_click();
    if(!(buttons&1u)) {
        window_dragging=0;
        window_resize_mode=0;
    }
    mouse_buttons=buttons;
}

__attribute__((noreturn))
void kmain(void) {
    serial_init();
    terminal_state_init(&terminal);
    serial_write("\r\ninfinitOS x86_64 kernel starting...\r\n");
    timer_init();
    if (framebuffer_request.response &&
        framebuffer_request.response->framebuffer_count > 0) {
        fb=framebuffer_request.response->framebuffers[0];
        if (fb && fb->address && fb->bpp==32 && fb->memory_model==1) {
            desktop();
            serial_write("Framebuffer desktop rendered.\r\n");
        } else {
            serial_write("Framebuffer format unsupported; serial mode only.\r\n");
        }
    } else {
        serial_write("No framebuffer returned by bootloader.\r\n");
    }
    mouse_init();
    desktop_redraw();
    if(mouse_available) { serial_write("PS/2 mouse active.\r\n"); cursor_draw(); }
    else serial_write("PS/2 mouse unavailable.\r\n");
    serial_write("PS/2 keyboard polling active. Press F1 for terminal.\r\n");
    uint64_t last_frame_ms = 0;
    for (;;) {
        timer_poll();
        keyboard_poll();
        mouse_poll();
        if (animation_ms-last_frame_ms >= 50) {
            last_frame_ms = animation_ms;
            desktop_redraw();
        }
        __asm__ volatile ("pause");
    }
}
