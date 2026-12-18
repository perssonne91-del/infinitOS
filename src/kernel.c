#include <stdint.h>
#include <stddef.h>
#include "mm/pmm.h"
#include "mm/vmm.h"
#include "fs/vfs.h"
#include "fs/ramdisk.h"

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
static void pixel(uint64_t x, uint64_t y, uint32_t c) {
    if (!fb || x >= fb->width || y >= fb->height || fb->bpp != 32) return;
    *(volatile uint32_t *)((uintptr_t)fb->address + y * fb->pitch + x * 4) = c;
}
static void rect(uint64_t x, uint64_t y, uint64_t w, uint64_t h, uint32_t c) {
    if (!fb) return;
    if (x >= fb->width || y >= fb->height) return;
    if (w > fb->width - x) w = fb->width - x;
    if (h > fb->height - y) h = fb->height - y;
    for (uint64_t yy = y; yy < y + h; yy++)
        for (uint64_t xx = x; xx < x + w; xx++) pixel(xx, yy, c);
}
static void circle(uint64_t cx, uint64_t cy, uint64_t r, uint32_t c) {
    for (int64_t y = -(int64_t)r; y <= (int64_t)r; y++)
        for (int64_t x = -(int64_t)r; x <= (int64_t)r; x++)
            if (x*x + y*y <= (int64_t)(r*r))
                pixel((uint64_t)((int64_t)cx+x), (uint64_t)((int64_t)cy+y), c);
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
        case '/': { static const uint8_t g[5]={0x01,0x02,0x04,0x08,0x10}; return g; }
        case '.': { static const uint8_t g[5]={0,0x60,0x60,0,0}; return g; }
        default:return blank;
    }
}
static void text(uint64_t x,uint64_t y,const char *s,uint32_t color,uint64_t scale) {
    while (*s) {
        const uint8_t *g=glyph(*s++);
        for (uint64_t col=0;col<5;col++)
            for (uint64_t row=0;row<7;row++)
                if (g[col] & (1u<<row)) rect(x+col*scale,y+row*scale,scale,scale,color);
        x += 6*scale;
    }
}
static void desktop(void) {
    uint64_t w=fb->width,h=fb->height;
    /* Blue-violet layered wallpaper inspired by the supplied desktop reference. */
    for(uint64_t y=0;y<h;y++) {
        uint32_t r=42+(uint32_t)(y*38/(h?h:1));
        uint32_t g=105+(uint32_t)(y*20/(h?h:1));
        uint32_t bl=205+(uint32_t)(y*35/(h?h:1));
        rect(0,y,w,1,(r<<16)|(g<<8)|bl);
    }
    for(uint64_t y=0;y<h;y+=3) {
        uint64_t wave=(y*7)% (w?w:1);
        rect(wave,y,w/3,2,0x005a9de8);
        if(wave>w/5) rect(wave-w/5,y,w/5,1,0x0079b8ef);
    }
    circle(w*3/4,h/3,h/5,0x004a8fdb);
    circle(w*3/4,h/3,h/7,0x0068a9eb);
    circle(w*3/4,h/3,h/11,0x0085c4f4);
    rect(0,0,w,38,0x00e3effb);
    rect(0,37,w,1,0x0089a9ca);
    circle(20,18,8,0x004c9dd8); circle(20,18,4,0x00eaf7ff);
    text(35,12,"INFINITOS",0x001d3553,1);
    text(110,12,"FILE",0x002c4664,1);
    text(145,12,"EDIT",0x002c4664,1);
    text(180,12,"VIEW",0x002c4664,1);
    text(220,12,"WINDOW",0x002c4664,1);
    text(278,12,"HELP",0x002c4664,1);
    if(w>360) {
        text(w-150,12,"WIFI",0x002c4664,1);
        text(w-110,12,"SOUND",0x002c4664,1);
        text(w-55,12,"--:--",0x001d3553,1);
    }
    /* Desktop shortcuts down the left edge. */
    const char *side[5]={"BROWSER","STORE","FILES","TERMINAL","SETTINGS"};
    for(int i=0;i<5;i++) {
        uint64_t sy=54+(uint64_t)i*70;
        rect(13,sy,30,25,(uint32_t[]){0x003eacd9,0x00b8e4f3,0x007ac5e8,0x003dba9a,0x007b68c8}[i]);
        rect(17,sy+4,22,17,0x00dff5ff);
        text(8,sy+31,side[i],0x00ffffff,1);
    }
    /* Main glass welcome panel and app launcher. */
    uint64_t pw=w*3/5,ph=h*3/4,px=(w-pw)/2,py=(h-ph)/2+18;
    if(pw<260){px=12;pw=w>24?w-24:w;}
    if(ph<150){py=52;ph=h>120?h-170:40;}
    rect(px+6,py+8,pw,ph,0x00375b91);
    rect(px,py,pw,ph,0x00dceafa);
    rect(px,py,pw,3,0x00ffffff);
    circle(px+43,py+43,16,0x004b9fd8); circle(px+43,py+43,8,0x00f4fbff);
    text(px+70,py+28,"WELCOME TO INFINITOS",0x001c3859,2);
    text(px+24,py+68,"YOUR DESKTOP",0x003e6389,1);
    const char *labels[9]={"BROWSER","STORE","TERMINAL","SETTINGS","FILES","THEME","VIBZ","CALCULATOR","SECURITY"};
    uint32_t colors[9]={0x004b9fe0,0x0037a9d8,0x002d4059,0x007c8ca8,0x003d91d0,0x007b68c8,0x00c34c86,0x0084a96b,0x00c47a45};
    uint64_t gap=8,tilew=(pw-32-gap*2)/3,tileh=48;
    uint64_t gridw=tilew*3+gap*2,startx=px+(pw>gridw?(pw-gridw)/2:8);
    uint64_t starty=py+ph-3*tileh-2*gap-12;
    for(int i=0;i<9;i++) {
        uint64_t tx=startx+(uint64_t)(i%3)*(tilew+gap);
        uint64_t ty=starty+(uint64_t)(i/3)*(tileh+gap);
        rect(tx+2,ty+3,tilew,tileh,0x008aa8c6);
        rect(tx,ty,tilew,tileh,0x00f0f7ff);
        rect(tx+1,ty+1,tilew-2,2,0x00ffffff);
        uint64_t ix=tx+(tilew-24)/2;
        rect(ix,ty+7,24,18,colors[i]);
        rect(ix+3,ty+9,18,2,0x00e9f8ff);
        text(tx+6,ty+32,labels[i],0x002d4969,1);
    }
    /* Bottom translucent dock. */
    uint64_t dockw=280,dockx=(w-dockw)/2,docky=h>58?h-52:0;
    rect(dockx+3,docky+4,dockw,42,0x00506d94);
    rect(dockx,docky,dockw,42,0x00e4f1ff);
    rect(dockx+2,docky+2,dockw-4,2,0x00ffffff);
    for(int i=0;i<5;i++) {
        uint64_t cx=dockx+30+(uint64_t)i*55;
        circle(cx,docky+21,12,(uint32_t[]){0x004b9fe0,0x00d5a34d,0x0045b88a,0x00dc667a,0x006b7c9c}[i]);
        circle(cx,docky+21,5,0x00f5fbff);
    }
    text(12,h>20?h-18:0,"INFINITOS",0x00ffffff,1);
}

/* Real polling PS/2 keyboard input (set-1 scancodes), with a small built-in
 * recovery/debug terminal. This is deliberately limited to legacy PS/2 input;
 * USB HID and laptop I2C-HID touchpads need separate drivers. */
static int terminal_open;
static int left_shift, right_shift;
static char terminal_line[96];
static size_t terminal_length;
static const char *terminal_output = "Type HELP for commands.";
static char terminal_buffer[1024];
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

static int string_equal(const char *a, const char *b) {
    while (*a && *b && *a == *b) { ++a; ++b; }
    return *a == 0 && *b == 0;
}
static int string_starts(const char *text, const char *prefix) {
    while (*prefix) {
        if (!*text || *text != *prefix) return 0;
        ++text;
        ++prefix;
    }
    return 1;
}
static void terminal_buffer_clear(void) {
    terminal_buffer[0] = 0;
}
static void terminal_buffer_append_char(char c) {
    size_t used = 0;
    while (terminal_buffer[used]) ++used;
    if (used + 1 < sizeof terminal_buffer) {
        terminal_buffer[used] = c;
        terminal_buffer[used + 1] = 0;
    }
}
static void terminal_buffer_append(const char *string) {
    while (*string) terminal_buffer_append_char(*string++);
}
static void terminal_list_files(void) {
    terminal_buffer_clear();
    if (!vfs_count()) terminal_buffer_append("NO FILES\n");
    for (size_t i = 0; i < vfs_count(); ++i) {
        const vfs_file *file = vfs_at(i);
        terminal_buffer_append(file->path);
        terminal_buffer_append("\n");
    }
    terminal_output = terminal_buffer;
}
static void terminal_find_files(const char *query) {
    vfs_match matches[VFS_MAX_MATCHES];
    size_t count = vfs_index_search(query, matches, VFS_MAX_MATCHES);
    terminal_buffer_clear();
    if (!count) {
        terminal_buffer_append("NO MATCH\n");
    } else {
        size_t shown = count < VFS_MAX_MATCHES ? count : VFS_MAX_MATCHES;
        for (size_t i = 0; i < shown; ++i) {
            terminal_buffer_append(matches[i].path);
            terminal_buffer_append("\n");
        }
        if (count > VFS_MAX_MATCHES) terminal_buffer_append("...\n");
    }
    terminal_output = terminal_buffer;
}
static void terminal_cat_file(const char *path) {
    const vfs_file *file = vfs_get(path);
    if (!file) {
        terminal_output = "FILE NOT FOUND";
        return;
    }
    if (file->size >= sizeof terminal_buffer) {
        terminal_output = "FILE TOO LARGE";
        return;
    }
    terminal_buffer_clear();
    for (size_t i = 0; i < file->size; ++i) {
        if (!file->data[i]) {
            terminal_output = "BINARY FILE";
            return;
        }
        terminal_buffer_append_char((char)file->data[i]);
    }
    terminal_output = terminal_buffer;
}
static void terminal_draw(void) {
    if (!fb || !terminal_open) return;
    uint64_t w = fb->width > 540 ? 520 : fb->width - 16;
    uint64_t x = (fb->width - w) / 2;
    uint64_t y = 62;
    rect(x, y, w, 210, 0x00101825);
    rect(x, y, w, 3, 0x007b8cff);
    text(x + 12, y + 12, "INFINITOS TERMINAL", 0x00ffffff, 1);
    text(x + 12, y + 34, "HELP ABOUT VERSION LS FIND CAT CLEAR EXIT", 0x00a9c5e5, 1);
    const char *line = terminal_output;
    uint64_t line_y = y + 56;
    while (*line && line_y < y + 104) {
        char output_line[96];
        size_t length = 0;
        while (*line && *line != '\n' && length < 95) output_line[length++] = *line++;
        output_line[length] = 0;
        if (length == 95) while (*line && *line != '\n') ++line;
        text(x + 12, line_y, output_line, 0x00dce7f5, 1);
        line_y += 14;
        if (*line == '\n') ++line;
    }
    text(x + 12, y + 124, ">", 0x007b8cff, 1);
    text(x + 24, y + 124, terminal_line, 0x00ffffff, 1);
    text(x + 12, y + 190, "F1 CLOSE  |  ENTER RUN  |  LS FIND CAT", 0x008fa2bd, 1);
}
static void terminal_command(void) {
    if (string_equal(terminal_line, "HELP")) {
        terminal_output = "Commands: HELP ABOUT VERSION LS FIND CAT CLEAR EXIT";
    } else if (string_equal(terminal_line, "ABOUT")) {
        terminal_output = "Independent infinitOS x86-64 kernel.";
    } else if (string_equal(terminal_line, "VERSION")) {
        terminal_output = "infinitOS x64 development build.";
    } else if (string_equal(terminal_line, "LS")) {
        terminal_list_files();
    } else if (string_starts(terminal_line, "FIND ")) {
        if (terminal_line[5]) terminal_find_files(terminal_line + 5);
        else terminal_output = "Usage: FIND TEXT";
    } else if (string_starts(terminal_line, "CAT ")) {
        if (terminal_line[4]) terminal_cat_file(terminal_line + 4);
        else terminal_output = "Usage: CAT PATH";
    } else if (string_equal(terminal_line, "CLEAR")) {
        terminal_buffer_clear();
        terminal_output = terminal_buffer;
    } else if (string_equal(terminal_line, "EXIT")) {
        terminal_open = 0;
        terminal_length = 0;
        terminal_line[0] = 0;
        desktop();
        return;
    } else if (terminal_length == 0) {
        terminal_output = "Type HELP for commands.";
    } else {
        terminal_output = "Unknown command. Type HELP.";
    }
    serial_write("infinitOS terminal command: ");
    serial_write(terminal_line);
    serial_write("\r\n");
    terminal_length = 0;
    terminal_line[0] = 0;
    terminal_draw();
}
static void keyboard_handle(uint8_t sc) {
    if (sc == 0x2a) { left_shift = 1; return; }
    if (sc == 0xaa) { left_shift = 0; return; }
    if (sc == 0x36) { right_shift = 1; return; }
    if (sc == 0xb6) { right_shift = 0; return; }
    if (sc & 0x80) return;
    if (sc == 0x3b) {
        terminal_open = !terminal_open;
        terminal_length = 0;
        terminal_line[0] = 0;
        if (terminal_open) terminal_draw(); else desktop();
        return;
    }
    if (!terminal_open) return;
    if (sc == 0x1c) { terminal_command(); return; }
    if (sc == 0x0e) {
        if (terminal_length) terminal_line[--terminal_length] = 0;
        terminal_draw();
        return;
    }
    if (sc < 58 && keymap[left_shift || right_shift][sc] &&
        keymap[left_shift || right_shift][sc][0] &&
        terminal_length + 1 < sizeof terminal_line) {
        terminal_line[terminal_length++] = keymap[left_shift || right_shift][sc][0];
        terminal_line[terminal_length] = 0;
        terminal_draw();
    }
}
static void keyboard_poll(void) {
    /* Status bit 0 means the controller has a byte ready. */
    if (inb(0x64) & 1u) keyboard_handle(inb(0x60));
}


/* Polled PS/2 auxiliary-port mouse driver (3-byte packets). */
static int mouse_available;
static uint8_t mouse_packet[3];
static unsigned mouse_packet_index;
static int mouse_x, mouse_y;
static uint8_t mouse_buttons;
static int active_app = -1;
static int window_x = -1, window_y = -1;
static int window_dragging, drag_dx, drag_dy;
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
static void app_draw(void) {
    if(!fb || active_app<0) return;
    uint64_t w=fb->width>560?520:fb->width-24,h=fb->height>360?270:fb->height-100;
    uint64_t x=window_x>=0?(uint64_t)window_x:(fb->width-w)/2;
    uint64_t y=window_y>=0?(uint64_t)window_y:(fb->height-h)/2;
    if(x+w>fb->width)x=fb->width-w;
    if(y+h>fb->height)y=fb->height-h;
    rect(x+6,y+8,w,h,0x00405c80);
    rect(x,y,w,h,0x00eaf3fc);
    rect(x,y,w,34,0x00d2e3f4);
    rect(x,y+33,w,1,0x0096b4d2);
    circle(x+15,y+17,4,0x00e66b78);
    circle(x+28,y+17,4,0x00e7bd55);
    circle(x+41,y+17,4,0x0057b987);
    text(x+56,y+13,app_names[active_app],0x00213d5a,1);
    rect(x+w-30,y+7,20,20,0x00df6674);
    text(x+w-24,y+13,"X",0x00ffffff,1);
    if(active_app==2) {
        rect(x+10,y+44,w-20,h-54,0x001b2738);
        text(x+22,y+56,"INFINITOS TERMINAL",0x00e8f4ff,1);
        text(x+22,y+82,"HELP  ABOUT  VERSION  CLEAR  EXIT",0x00a9c5e5,1);
        text(x+22,y+111,"F1 OPENS THE KEYBOARD TERMINAL",0x00ffffff,1);
    } else if(active_app==7) {
        text(x+22,y+54,"CALCULATOR",0x00213d5a,2);
        rect(x+20,y+88,w-40,38,0x00ffffff);
        text(x+32,y+103,"0",0x00213d5a,2);
        const char *keys[12]={"7","8","9","+","4","5","6","-","1","2","3","="};
        for(int i=0;i<12;i++) {
            uint64_t bx=x+22+(uint64_t)(i%4)*((w-52)/4),by=y+140+(uint64_t)(i/4)*30;
            rect(bx,by,(w-60)/4,24,0x00c7def2);
            text(bx+12,by+8,keys[i],0x00213d5a,1);
        }
        text(x+22,y+h-22,"Calculator layout preview - input engine pending",0x00506d8a,1);
    } else {
        text(x+22,y+58,"WELCOME",0x00213d5a,2);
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
    desktop();
    if(active_app>=0) app_draw();
    if(terminal_open) terminal_draw();
    cursor_draw();
}
static void mouse_click(void) {
    if(!fb) return;
    if(active_app>=0) {
        uint64_t w=fb->width>560?520:fb->width-24, h=fb->height>360?270:fb->height-100;
        uint64_t x=window_x>=0?(uint64_t)window_x:(fb->width-w)/2;
        uint64_t y=window_y>=0?(uint64_t)window_y:(fb->height-h)/2;
        if(x+w>fb->width) x=fb->width-w;
        if(y+h>fb->height) y=fb->height-h;
        if(mouse_x>=(int)x && mouse_x<(int)(x+w) && mouse_y>=(int)y && mouse_y<(int)(y+34)) {
            if(mouse_x>=(int)(x+w-34)) { active_app=-1; window_dragging=0; }
            else { window_dragging=1; drag_dx=mouse_x-(int)x; drag_dy=mouse_y-(int)y; }
        }
        desktop_redraw(); return;
    }
    uint64_t w=fb->width,h=fb->height;
    /* Vertical launcher shortcuts. */
    for(int i=0;i<5;i++) {
        int sy=54+i*70;
        if(mouse_x>=8 && mouse_x<52 && mouse_y>=sy && mouse_y<sy+48) {
            active_app=(int[]){0,1,4,2,3}[i];
            window_x=-1; window_y=-1; window_dragging=0; desktop_redraw(); return;
        }
    }
    uint64_t pw=w*3/5,ph=h*3/4,px=(w-pw)/2,py=(h-ph)/2+22;
    if(pw<260){px=12;pw=w>24?w-24:w;}
    if(ph<150){py=70;ph=h>120?h-170:40;}
    uint64_t gap=8,tilew=(pw-32-gap*2)/3,tileh=48;
    uint64_t gridw=tilew*3+gap*2,startx=px+(pw>gridw?(pw-gridw)/2:8);
    uint64_t starty=py+ph-3*tileh-2*gap-12;
    for(int i=0;i<9;i++){
        int tx=(int)(startx+(uint64_t)(i%3)*(tilew+gap));
        int ty=(int)(starty+(uint64_t)(i/3)*(tileh+gap));
        if(mouse_x>=tx && mouse_x<tx+(int)tilew && mouse_y>=ty && mouse_y<ty+(int)tileh) {
            active_app=i; window_x=-1; window_y=-1; window_dragging=0; desktop_redraw(); return;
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
    if(nx!=mouse_x || ny!=mouse_y) { mouse_x=nx; mouse_y=ny; if(window_dragging && active_app>=0) { window_x=mouse_x-drag_dx; window_y=mouse_y-drag_dy; if(window_x<0) window_x=0; if(window_y<44) window_y=44; } desktop_redraw(); }
    if((buttons&1u) && !(mouse_buttons&1u)) mouse_click();
    if(!(buttons&1u)) window_dragging=0;
    mouse_buttons=buttons;
}

__attribute__((noreturn))
void kmain(void) {
    serial_init();
    serial_write("\r\ninfinitOS x86_64 kernel starting...\r\n");
    if (!ramdisk_init()) serial_write("VFS ramdisk initialization failed.\r\n");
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
    if(mouse_available) { serial_write("PS/2 mouse active.\\r\\n"); cursor_draw(); }
    else serial_write("PS/2 mouse unavailable.\\r\\n");
    serial_write("PS/2 keyboard polling active. Press F1 for terminal.\\r\\n");
    for (;;) {
        keyboard_poll();
        mouse_poll();
        __asm__ volatile ("pause");
    }
}
