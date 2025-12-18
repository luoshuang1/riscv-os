/* kernel/vmm.h
 * 虚拟内存管理器（Virtual Memory Manager）
 * 页表管理接口
 */

#ifndef _VMM_H_
#define _VMM_H_

#include "riscv.h"

/* 创建新的页表 */
pagetable_t create_pagetable(void);

/* 销毁页表（释放所有页表页） */
void destroy_pagetable(pagetable_t pt);

/* 映射单个页面 */
int map_page(pagetable_t pt, uint64 va, uint64 pa, int perm);

/* 映射一个区域（多个页面） */
int map_region(pagetable_t pt, uint64 va, uint64 pa, uint64 size, int perm);

/* 查找页表项（不创建） */
pte_t* walk_lookup(pagetable_t pt, uint64 va);

/* 查找或创建页表项 */
pte_t* walk_create(pagetable_t pt, uint64 va);

/* 打印页表内容（调试用） */
void dump_pagetable(pagetable_t pt, int level);

/* 内核页表（全局变量） */
extern pagetable_t kernel_pagetable;

#endif /* _VMM_H_ */


