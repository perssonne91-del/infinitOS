#ifndef INFINITOS_VMM_H
#define INFINITOS_VMM_H
#include <stdint.h>
#define VMM_PRESENT 0x001ull
#define VMM_WRITE   0x002ull
#define VMM_USER    0x004ull
#define VMM_NX      (1ull << 63)
typedef struct { uint64_t *pml4; uint64_t physical; } vmm_space;
int vmm_create(vmm_space *space, uint64_t kernel_pml4_physical, uint64_t hhdm_offset);
int vmm_map(vmm_space *space, uint64_t virtual_address, uint64_t physical_address, uint64_t flags, uint64_t hhdm_offset);
int vmm_unmap(vmm_space *space, uint64_t virtual_address, uint64_t hhdm_offset);
uint64_t vmm_translate(vmm_space *space, uint64_t virtual_address, uint64_t hhdm_offset);
#endif
