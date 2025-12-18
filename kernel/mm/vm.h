/*
 * vm.h - 虚拟内存管理函数声明
 */

#ifndef _VM_H_
#define _VM_H_

#include "riscv.h"

// 页表类型已在 riscv.h 中定义，这里不需要重复定义

// 页表操作
pte_t* walk(pagetable_t pagetable, uint64 va, int alloc);
int map_pages(pagetable_t pagetable, uint64 va, uint64 pa, uint64 size, int perm);
int mappages(pagetable_t pagetable, uint64 va, uint64 size, uint64 pa, int perm);  // 别名
uint64 walkaddr(pagetable_t pagetable, uint64 va);

// 内核页表
extern pagetable_t kernel_pagetable;
void kvminit(void);
void kvminithart(void);
void dump_pagetable(pagetable_t pt);

// 用户空间复制函数
int copyin(pagetable_t pagetable, char *dst, uint64 srcva, uint64 len);
int copyout(pagetable_t pagetable, uint64 dstva, char *src, uint64 len);

#endif /* _VM_H_ */

