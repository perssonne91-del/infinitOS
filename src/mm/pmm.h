#ifndef INFINITOS_PMM_H
#define INFINITOS_PMM_H
#include <stddef.h>
#include <stdint.h>
#define PMM_PAGE_SIZE 4096ull
#define PMM_MAX_PHYS 0x100000000ull
#define PMM_MAX_PAGES (PMM_MAX_PHYS / PMM_PAGE_SIZE)
typedef struct { uint64_t base, length, type; } pmm_region;
int pmm_init(const pmm_region *regions, size_t count);
uint64_t pmm_alloc_page(void);
void pmm_free_page(uint64_t physical_address);
uint64_t pmm_free_pages(void);
#endif
