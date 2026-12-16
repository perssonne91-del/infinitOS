#include "../src/compat/pe64.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

static void w16(unsigned char *p, unsigned v) {
    p[0]=(unsigned char)v; p[1]=(unsigned char)(v>>8);
}
static void w32(unsigned char *p, unsigned v) {
    p[0]=(unsigned char)v; p[1]=(unsigned char)(v>>8);
    p[2]=(unsigned char)(v>>16); p[3]=(unsigned char)(v>>24);
}
static void w64(unsigned char *p, unsigned long long v) {
    w32(p,(unsigned)v); w32(p+4,(unsigned)(v>>32));
}
static void make_pe(unsigned char *b, size_t n) {
    memset(b,0,n);
    b[0]='M'; b[1]='Z'; w32(b+0x3c,0x80);
    w32(b+0x80,0x00004550);
    w16(b+0x84,0x8664); w16(b+0x86,1); w16(b+0x94,240);
    unsigned char *o=b+0x98;
    w16(o,0x20b); w32(o+16,0x1000); w64(o+24,0x140000000ull);
    w32(o+32,0x1000); w32(o+36,0x200);
    w32(o+56,0x2000); w32(o+60,0x200); w32(o+108,16);
    unsigned char *s=o+240;
    memcpy(s,".text",5); w32(s+8,0x100); w32(s+12,0x1000);
    w32(s+16,0x200); w32(s+20,0x200); w32(s+36,0x60000020);
}
int main(void) {
    unsigned char file[0x400];
    pe64_image image;
    make_pe(file,sizeof file);
    assert(pe64_inspect(file,sizeof file,&image)==PE64_OK);
    assert(image.section_count==1 && image.entry_point_rva==0x1000);
    assert(image.image_base==0x140000000ull);
    assert(image.sections[0].raw_offset==0x200);
    assert(pe64_inspect(file,32,&image)==PE64_ERR_TRUNCATED);
    file[0]='X';
    assert(pe64_inspect(file,sizeof file,&image)==PE64_ERR_DOS_SIGNATURE);
    make_pe(file,sizeof file);
    w16(file+0x84,0x14c);
    assert(pe64_inspect(file,sizeof file,&image)==PE64_ERR_MACHINE);
    make_pe(file,sizeof file);
    w32(file+0x98+32,3);
    assert(pe64_inspect(file,sizeof file,&image)==PE64_ERR_ALIGNMENT);
    puts("PE64 parser tests passed (inspection only; no execution).");
    return 0;
}
