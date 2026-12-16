#include "vmm.h"
#include "pmm.h"
#define ADDR_MASK 0x000ffffffffff000ull
static uint64_t *table_ptr(uint64_t physical, uint64_t hhdm) { return (uint64_t *)(uintptr_t)(physical+hhdm); }
static void zero_page(uint64_t *p) { for (unsigned i=0;i<512;i++) p[i]=0; }
static uint64_t new_table(uint64_t hhdm) {
    uint64_t p=pmm_alloc_page();
    if (!p) return 0;
    zero_page(table_ptr(p,hhdm));
    return p;
}
int vmm_create(vmm_space *space, uint64_t kernel_pml4_physical, uint64_t hhdm) {
    if (!space || !kernel_pml4_physical) return 0;
    uint64_t p=new_table(hhdm);
    if (!p) return 0;
    uint64_t *dst=table_ptr(p,hhdm), *src=table_ptr(kernel_pml4_physical,hhdm);
    /* Preserve supervisor kernel/HHDM mappings; lower half starts empty. */
    for (unsigned i=256;i<512;i++) dst[i]=src[i];
    space->physical=p; space->pml4=dst;
    return 1;
}
int vmm_map(vmm_space *s, uint64_t va, uint64_t pa, uint64_t flags, uint64_t hhdm) {
    if (!s || !s->pml4 || (va&4095u) || (pa&4095u) || pa>ADDR_MASK) return 0;
    if (va>>47) return 0; /* user mappings are restricted to canonical lower half */
    uint64_t indices[4]={(va>>39)&511u,(va>>30)&511u,(va>>21)&511u,(va>>12)&511u};
    uint64_t *table=s->pml4;
    for (unsigned level=0;level<3;level++) {
        uint64_t e=table[indices[level]];
        if (!(e&VMM_PRESENT)) {
            uint64_t child=new_table(hhdm);
            if (!child) return 0;
            table[indices[level]]=child|VMM_PRESENT|VMM_WRITE|VMM_USER;
            e=table[indices[level]];
        } else if (!(e&VMM_USER)) {
            /* Promote intermediate entries so user pages are reachable. */
            table[indices[level]]=e|VMM_USER;
            e=table[indices[level]];
        }
        table=table_ptr(e&ADDR_MASK,hhdm);
    }
    if (table[indices[3]]&VMM_PRESENT) return 0;
    table[indices[3]]=(pa&ADDR_MASK)|(flags& (VMM_WRITE|VMM_USER|VMM_NX))|VMM_PRESENT;
    return 1;
}
int vmm_unmap(vmm_space *s, uint64_t va, uint64_t hhdm) {
    if (!s || !s->pml4 || (va&4095u) || (va>>47)) return 0;
    uint64_t ix[4]={(va>>39)&511u,(va>>30)&511u,(va>>21)&511u,(va>>12)&511u};
    uint64_t *t=s->pml4;
    for(unsigned l=0;l<3;l++){uint64_t e=t[ix[l]];if(!(e&VMM_PRESENT))return 0;t=table_ptr(e&ADDR_MASK,hhdm);}
    if(!(t[ix[3]]&VMM_PRESENT))return 0;
    t[ix[3]]=0;\n#ifdef INFINITOS_KERNEL\n    __asm__ volatile("invlpg (%0)"::"r"(va):"memory");\n#endif\n    return 1;
}
uint64_t vmm_translate(vmm_space *s, uint64_t va, uint64_t hhdm) {
    if(!s||!s->pml4||(va>>47))return 0;
    uint64_t ix[4]={(va>>39)&511u,(va>>30)&511u,(va>>21)&511u,(va>>12)&511u};
    uint64_t *t=s->pml4;
    for(unsigned l=0;l<3;l++){uint64_t e=t[ix[l]];if(!(e&VMM_PRESENT))return 0;t=table_ptr(e&ADDR_MASK,hhdm);}
    uint64_t e=t[ix[3]];return (e&VMM_PRESENT)?((e&ADDR_MASK)|(va&4095u)):0;
}
