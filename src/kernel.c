#include <stdint.h>
#include <stddef.h>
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
    rect(0,0,w,h,0x0010182d);
    for (uint64_t y=0;y<h;y+=4) {
        uint32_t shade=(uint32_t)(22 + (y*22/(h?h:1)));
        rect(0,y,w,4,(shade<<16)|((shade+8)<<8)|(shade+28));
    }
    /* Desktop status bar. Network, audio and clock remain unavailable until their drivers/services exist. */
    rect(0,0,w,44,0x00202a3b);
    rect(0,43,w,1,0x006f829f);
    circle(22,21,9,0x007b8cff);
    circle(22,21,4,0x00ffffff);
    text(39,14,"INFINITOS",0x00ffffff,1);
    text(112,17,"FILE",0x00dce7f5,1);
    text(148,17,"EDIT",0x00dce7f5,1);
    text(184,17,"VIEW",0x00dce7f5,1);
    text(224,17,"GAME",0x00dce7f5,1);
    text(270,17,"HELP",0x00dce7f5,1);
    if (w>360) {
        text(w-146,17,"WIFI",0x00dce7f5,1);
        text(w-108,17,"SOUND",0x00dce7f5,1);
        text(w-58,17,"--:--",0x00ffffff,1);
    }
    text(14,52,"GAME MODE: OFF",0x00b8c7e8,1);
    /* welcome panel */
    uint64_t pw=w*3/5, ph=h*3/4, px=(w-pw)/2, py=(h-ph)/2+22;
    if (pw<260) {px=12;pw=w>24?w-24:w;}
    if (ph<150) {py=70;ph=h>120?h-170:40;}
    rect(px+5,py+7,pw,ph,0x00101825);
    rect(px,py,pw,ph,0x00232f49);
    rect(px,py,pw,3,0x007b8cff);
    circle(px+45,py+47,18,0x007b8cff);
    circle(px+45,py+47,8,0x00ffffff);
    text(px+76,py+30,"WELCOME TO INFINITOS",0x00ffffff,2);
    text(px+28,py+85,"YOUR NEW DESKTOP STARTS HERE",0x00c5d2e8,1);
    /* Default application shortcuts are still placeholders pending their app runtime. */
    const char *labels[9]={"BROWSER","STORE","TERMINAL","SETTINGS","FILES","THEME","VIBZ","CALCULATOR","INFINIT SECURITY"};
    uint32_t colors[9]={0x004b8fe8,0x0035a9d8,0x002a3040,0x007c8ca8,0x003d91d0,0x007b68c8,0x00c34c86,0x0084a96b,0x00c47a45};
    uint64_t gap=8, tilew=(pw-32-gap*2)/3, tileh=48;
    uint64_t gridw=tilew*3+gap*2;
    uint64_t startx=px+(pw>gridw?(pw-gridw)/2:8);
    uint64_t starty=py+ph-3*tileh-2*gap-12;
    for (int i=0;i<9;i++) {
        uint64_t tx=startx+(uint64_t)(i%3)*(tilew+gap);
        uint64_t ty=starty+(uint64_t)(i/3)*(tileh+gap);
        rect(tx+2,ty+3,tilew,tileh,0x00101825);
        rect(tx,ty,tilew,tileh,0x00404d65);
        rect(tx+1,ty+1,tilew-2,2,0x0096b8df);
        rect(tx+4,ty+4,tilew-8,tileh-8,0x00303e59);
        uint64_t ix=tx+(tilew-24)/2;
        rect(ix,ty+7,24,18,colors[i]);
        rect(ix+3,ty+9,18,2,0x00dceaff);
        if (i==0) circle(ix+12,ty+16,6,0x00d7f0ff);
        if (i==1) { rect(ix+5,ty+13,14,8,0x00dceaff); rect(ix+8,ty+10,8,3,0x00dceaff); }
        if (i==2) { rect(ix+4,ty+12,16,2,0x00ffffff); rect(ix+4,ty+17,11,2,0x00ffffff); }
        if (i==3) { circle(ix+12,ty+16,7,0x00aebdd0); circle(ix+12,ty+16,3,0x00303e59); }
        if (i==4) { rect(ix+4,ty+13,16,10,0x008fd0ff); rect(ix+4,ty+11,9,3,0x00c5e8ff); }
        if (i==5) circle(ix+12,ty+16,7,0x00e0d4ff);
        if (i==6) circle(ix+12,ty+16,7,0x00ffd5e8);
        if (i==7) { rect(ix+4,ty+10,16,13,0x00e6f4d8); rect(ix+7,ty+12,2,2,0x00406030); rect(ix+15,ty+12,2,2,0x00406030); }
        if (i==8) { rect(ix+5,ty+10,14,13,0x00ffe1c9); rect(ix+10,ty+13,4,7,0x007a3b20); }
        uint64_t labelw=(uint64_t)6;
        (void)labelw;
        text(tx+6,ty+32,labels[i],0x00ffffff,1);
    }
    /* translucent-style centered dock */
    uint64_t dockw=260, dockx=(w-dockw)/2, docky=h>62?h-54:0;
    rect(dockx+3,docky+3,dockw,42,0x00101825);
    rect(dockx,docky,dockw,42,0x00505d73);
    rect(dockx+2,docky+2,dockw-4,2,0x00a9c5e5);
    for (int i=0;i<5;i++) {
        uint64_t cx=dockx+26+(uint64_t)i*52;
        circle(cx,docky+21,11,(uint32_t[]){0x004b8fe8,0x0035a9d8,0x002a3040,0x007c8ca8,0x003d91d0}[i]);
        circle(cx,docky+21,4,0x00eaf5ff);
    }
    text(12,h>22?h-20:0,"INFINITOS  |  EARLY PREVIEW",0x00c5d2e8,1);
}


/* Real polling PS/2 keyboard input (set-1 scancodes), with a small built-in
 * recovery/debug terminal. This is deliberately limited to legacy PS/2 input;
 * USB HID and laptop I2C-HID touchpads need separate drivers. */
static int terminal_open;
static int left_shift, right_shift;
static char terminal_line[96];
static size_t terminal_length;
static const char *terminal_output = "Type HELP for commands.";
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
static void terminal_draw(void) {
    if (!fb || !terminal_open) return;
    uint64_t w = fb->width > 540 ? 520 : fb->width - 16;
    uint64_t x = (fb->width - w) / 2;
    uint64_t y = 62;
    rect(x, y, w, 174, 0x00101825);
    rect(x, y, w, 3, 0x007b8cff);
    text(x + 12, y + 12, "INFINITOS TERMINAL", 0x00ffffff, 1);
    text(x + 12, y + 34, "HELP  ABOUT  VERSION  CLEAR  EXIT", 0x00a9c5e5, 1);
    text(x + 12, y + 62, terminal_output, 0x00dce7f5, 1);
    text(x + 12, y + 94, ">", 0x007b8cff, 1);
    text(x + 24, y + 94, terminal_line, 0x00ffffff, 1);
    text(x + 12, y + 146, "F1 CLOSE TERMINAL  |  ENTER RUN COMMAND", 0x008fa2bd, 1);
}
static void terminal_command(void) {
    if (string_equal(terminal_line, "HELP")) {
        terminal_output = "Commands: HELP ABOUT VERSION CLEAR EXIT";
    } else if (string_equal(terminal_line, "ABOUT")) {
        terminal_output = "Independent infinitOS x86-64 kernel.";
    } else if (string_equal(terminal_line, "VERSION")) {
        terminal_output = "infinitOS x64 development build.";
    } else if (string_equal(terminal_line, "CLEAR")) {
        terminal_output = "Terminal cleared.";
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
    if (!fb || active_app<0) return;
    uint64_t w=fb->width>560?520:fb->width-24, h=fb->height>360?270:fb->height-100;
    uint64_t x=window_x>=0?(uint64_t)window_x:(fb->width-w)/2;
    uint64_t y=window_y>=0?(uint64_t)window_y:(fb->height-h)/2;
    if(x+w>fb->width) x=fb->width-w;
    if(y+h>fb->height) y=fb->height-h;
    rect(x+5,y+6,w,h,0x00101825); rect(x,y,w,h,0x00dce8f8);
    rect(x,y,w,34,0x00c5d5eb); rect(x,y+33,w,1,0x008da7c6);
    text(x+12,y+13,app_names[active_app],0x001b2940,1);
    rect(x+w-30,y+7,20,20,0x00e65f70);
    text(x+w-24,y+13,"X",0x00ffffff,1);
    if(active_app==2) {
        rect(x+12,y+48,w-24,h-60,0x00101825);
        text(x+24,y+62,"INFINITOS TERMINAL",0x00ffffff,1);
        text(x+24,y+88,"PRESS F1 TO USE THE COMMAND LINE",0x00c5d2e8,1);
    } else {
        text(x+24,y+66,"APPLICATION PREVIEW",0x00304058,2);
        text(x+24,y+104,"This app window is now clickable.",0x00304058,1);
        text(x+24,y+126,"More features will be implemented next.",0x00304058,1);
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
