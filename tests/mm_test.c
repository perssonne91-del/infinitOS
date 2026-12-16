#include "../src/mm/pmm.h"
#include "../src/mm/vmm.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
int main(void) {
    const size_t bytes=8u*1024u*1024u;
    uint8_t *ram=aligned_alloc(4096,bytes);
    assert(ram);
    for(size_t i=0;i<bytes;i++)ram[i]=0;
    pmm_region region={0x1000,bytes-0x1000,0};
    assert(pmm_init(&region,1));
    uint64_t before=pmm_free_pages();
    uint64_t a=pmm_alloc_page(), b=pmm_alloc_page();
    assert(a && b && a!=b && pmm_free_pages()==before-2);
    pmm_free_page(a); assert(pmm_free_pages()==before-1);
    pmm_free_page(a); assert(pmm_free_pages()==before-1);
    uint64_t hhdm=(uint64_t)(uintptr_t)ram-0x1000;
    uint64_t kernel_pml4=pmm_alloc_page();
    assert(kernel_pml4);
    uint64_t *kp=(uint64_t *)(uintptr_t)(kernel_pml4+hhdm);
    for(unsigned i=0;i<512;i++)kp[i]=0;
    kp[510]=0x12345003ull; /* verify upper-half kernel slot is preserved */
    vmm_space space={0};
    assert(vmm_create(&space,kernel_pml4,hhdm));
    assert(space.pml4[510]==kp[510]);
    uint64_t data_page=pmm_alloc_page();
    assert(data_page);
    assert(vmm_map(&space,0x400000,data_page,VMM_USER|VMM_WRITE|VMM_NX,hhdm));
    assert(vmm_translate(&space,0x400123,hhdm)==data_page+0x123);
    assert(!vmm_map(&space,0x400000,data_page,VMM_USER,hhdm));
    assert(vmm_unmap(&space,0x400000,hhdm));
    assert(vmm_translate(&space,0x400000,hhdm)==0);
    free(ram);
    puts("PMM/VMM tests passed (allocation, address-space clone, user mapping, translation, unmap).");
    return 0;
}
