#include "pmm.h"
#define BITMAP_BYTES (PMM_MAX_PAGES / 8u)
static uint8_t bitmap[BITMAP_BYTES];
static uint64_t free_count;
static int initialized;
static void set_used(uint64_t page) { bitmap[page >> 3] |= (uint8_t)(1u << (page & 7u)); }
static void set_free(uint64_t page) { bitmap[page >> 3] &= (uint8_t)~(1u << (page & 7u)); }
static int is_used(uint64_t page) { return (bitmap[page >> 3] >> (page & 7u)) & 1u; }
int pmm_init(const pmm_region *regions, size_t count) {
    if (!regions || !count) return 0;
    for (size_t i=0;i<sizeof bitmap;i++) bitmap[i]=0xff;
    free_count=0; initialized=0;
    for (size_t i=0;i<count;i++) {
        if (regions[i].type != 0 || !regions[i].length) continue;
        uint64_t start=regions[i].base;
        uint64_t end=start+regions[i].length;
        if (end < start) end=UINT64_MAX;
        if (start >= PMM_MAX_PHYS) continue;
        if (end > PMM_MAX_PHYS) end=PMM_MAX_PHYS;
        uint64_t first=(start+PMM_PAGE_SIZE-1u)/PMM_PAGE_SIZE;
        uint64_t last=end/PMM_PAGE_SIZE;
        for (uint64_t p=first;p<last;p++) {
            if (is_used(p)) { set_free(p); free_count++; }
        }
    }
    /* Physical page zero is never handed out. */
    if (!is_used(0)) { set_used(0); free_count--; }
    initialized=1;
    return free_count != 0;
}
uint64_t pmm_alloc_page(void) {
    if (!initialized) return 0;
    for (uint64_t p=1;p<PMM_MAX_PAGES;p++) {
        if (!is_used(p)) { set_used(p); free_count--; return p*PMM_PAGE_SIZE; }
    }
    return 0;
}
void pmm_free_page(uint64_t address) {
    if (!initialized || !address || (address & (PMM_PAGE_SIZE-1u)) || address>=PMM_MAX_PHYS) return;
    uint64_t p=address/PMM_PAGE_SIZE;
    if (is_used(p)) { set_free(p); free_count++; }
}
uint64_t pmm_free_pages(void) { return initialized ? free_count : 0; }
