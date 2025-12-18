/* kernel/pmm.h
 * 物理内存管理器（Physical Memory Manager）
 * 参考 xv6 的 kalloc.c 设计
 */

#ifndef _PMM_H_
#define _PMM_H_

#include "riscv.h"

/* 初始化物理内存管理器 */
void pmm_init(void);

/* 分配一个物理页（4KB），返回页的起始地址 */
void* alloc_page(void);

/* 释放一个物理页 */
void free_page(void* page);

/* 分配连续的n个页面（可选功能） */
void* alloc_pages(int n);

/* 获取内存统计信息（可选功能） */
void pmm_stats(void);

#endif /* _PMM_H_ */

