#ifndef __VM_H__
#define __VM_H__
#include "common.h"
#include "riscv.h"
extern pagetable_t kernel_pagetable;
void kvminit(void);
void kvminithart(void);
pte_t* walk(pagetable_t pt, u64 va, int alloc);
int map_pages(pagetable_t pt, u64 va, u64 pa, u64 size, int perm);
void dump_pagetable(pagetable_t pt);
#endif
