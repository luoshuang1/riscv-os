/* kernel/riscv.h
 * RISC-V 相关定义
 * 参考 xv6 实现
 */

#ifndef _RISCV_H_
#define _RISCV_H_

#include <stdint.h>

/* 类型定义 */
typedef uint64_t uint64;
typedef uint32_t uint32;
typedef uint16_t uint16;
typedef uint8_t uint8_t;

/* 页大小：4KB */
#define PGSIZE 4096
#define PGSHIFT 12

/* Sv39 虚拟地址格式：
 * [63:39] - 符号扩展（全0或全1）
 * [38:30] - VPN[2] (Level 2页表索引)
 * [29:21] - VPN[1] (Level 1页表索引)
 * [20:12] - VPN[0] (Level 0页表索引)
 * [11:0]  - 页内偏移
 */
#define VA_BITS 39
#define VPN_BITS 9
#define VPN_MASK 0x1FF  /* 9位掩码 */

/* 从虚拟地址提取各级VPN */
#define VPN_SHIFT(level) (PGSHIFT + VPN_BITS * (level))
#define VPN(va, level) (((va) >> VPN_SHIFT(level)) & VPN_MASK)

/* 页表项（PTE）格式：
 * [63:54] - 保留
 * [53:10] - PPN[2:0] (44位物理页号)
 * [9:8]   - RSW (保留给软件使用)
 * [7]     - D (Dirty)
 * [6]     - A (Accessed)
 * [5]     - G (Global)
 * [4]     - U (User)
 * [3]     - X (eXecutable)
 * [2]     - W (Write)
 * [1]     - R (Read)
 * [0]     - V (Valid)
 */
#define PTE_V (1L << 0)  /* Valid */
#define PTE_R (1L << 1)  /* Read */
#define PTE_W (1L << 2)  /* Write */
#define PTE_X (1L << 3)  /* eXecutable */
#define PTE_U (1L << 4)  /* User */
#define PTE_G (1L << 5)  /* Global */
#define PTE_A (1L << 6)  /* Accessed */
#define PTE_D (1L << 7)  /* Dirty */

/* 从PTE提取物理地址 */
#define PTE_PPN_SHIFT 10
#define PTE_PPN(pte) (((pte) >> PTE_PPN_SHIFT) << PGSHIFT)
#define PTE_FLAGS(pte) ((pte) & 0x3FF)

/* 将物理页号转换为PTE格式 */
#define PPN_PTE(ppn) (((ppn) >> (PGSHIFT - PTE_PPN_SHIFT)) << PTE_PPN_SHIFT)

/* 地址对齐宏 */
#define PGROUNDUP(sz) (((sz) + PGSIZE - 1) & ~(PGSIZE - 1))
#define PGROUNDDOWN(a) ((a) & ~(PGSIZE - 1))

/* SATP寄存器格式：
 * [63:60] - MODE (8 = Sv39)
 * [59:44] - ASID
 * [43:0]  - PPN (页表根物理页号)
 */
#define SATP_MODE_SV39 (8L << 60)
#define MAKE_SATP(pt) (SATP_MODE_SV39 | (((uint64)(pt)) >> PGSHIFT))

/* 页表类型 */
typedef uint64* pagetable_t;
typedef uint64 pte_t;

/* 内存布局定义（QEMU virt机器） */
#define KERNBASE 0x80000000L
#define PHYSTOP 0x88000000L  /* 128MB物理内存 */

/* 设备地址 */
#define UART0 0x10000000L
#define UART0_SIZE 0x100

/* 寄存器读写函数（内联汇编） */
static inline uint64 r_satp(void)
{
    uint64 x;
    __asm__ volatile("csrr %0, satp" : "=r" (x));
    return x;
}

static inline void w_satp(uint64 x)
{
    __asm__ volatile("csrw satp, %0" : : "r" (x));
}

static inline void sfence_vma(void)
{
    __asm__ volatile("sfence.vma zero, zero");
}

#endif /* _RISCV_H_ */

