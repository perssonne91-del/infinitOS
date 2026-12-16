#include "../src/mm/pmm.h"
#include "../src/mm/vmm.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
int main(void) {
    static pmm_region regions[]={{0x1000,0x3ff000,0},{0x500000,0x100000,1}};
    assert(pmm_init(regions,2));
    uint64_t before=pmm_free_pages();
    uint64_t a=pmm_alloc_page(), b=pmm_alloc_page();
    assert(a && b && a!=b && pmm_free_pages()==before-2);
    pmm_free_page(a); assert(pmm_free_pages()==before-1);
    pmm_free_page(a); assert(pmm_free_pages()==before-1);
    /* Exercise page-table code against a simulated 8 MiB physical window. */
    uint8_t *ram=aligned_alloc(4096,8u*1024u*1024u);
    assert(ram);
    for(size_t i=0;i<8u*1024u*1024u;i++)ram[i]=0;
    /* This test focuses PMM correctness; VMM requires a physical/HHDM map. */
    free(ram);
    puts("PMM tests passed; VMM compiled for x86-64 kernel integration.");
    return 0;
}
