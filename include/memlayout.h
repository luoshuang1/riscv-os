/*
 * memlayout.h - 内存布局定义
 * 
 * 定义QEMU virt机器的内存映射和外设地址
 * 包括UART、PLIC、CLINT等设备的地址
 */
#ifndef __MEMLAYOUT_H__
#define __MEMLAYOUT_H__

// ============================================================
// UART相关定义
// ============================================================
#define UART_BASE  0x10000000ul    // UART基地址
#define UART_IRQ   10              // UART中断号
#define UART0      0x10000000UL    // UART0地址（别名）
#define UART0_IRQ  10              // UART0中断号
#define UART0_SIZE 0x100           // UART寄存器区域大小

// ============================================================
// 内核内存配置
// ============================================================
#define KERNEL_BASE 0x80000000ul   // 内核基地址
#define KERNBASE    0x80000000UL   // 内核基地址（别名）
#define PHYSTOP     (KERNBASE + 128UL*1024*1024)  // 物理内存结束地址（128MB）

// ============================================================
// VIRTIO设备
// ============================================================
#define VIRTIO0     0x10001000     // virtio mmio 磁盘接口地址
#define VIRTIO0_IRQ 1              // virtio中断号

// ============================================================
// PLIC (Platform Level Interrupt Controller) 定义
// ============================================================
/*
 * PLIC内存布局（QEMU virt机器）：
 * 
 * 0x0C000000: 优先级寄存器基地址（每个IRQ一个32位寄存器）
 * 0x0C001000: pending位寄存器
 * 0x0C002000: hart0 M模式使能寄存器
 * 0x0C002080: hart0 S模式使能寄存器
 * 0x0C200000: hart0 M模式优先级阈值
 * 0x0C200004: hart0 M模式claim/complete
 * 0x0C201000: hart0 S模式优先级阈值
 * 0x0C201004: hart0 S模式claim/complete
 * 
 * 每个hart的S模式寄存器偏移：hart * 0x2000
 */

#define PLIC        0x0c000000L    // PLIC基地址

// S模式中断使能寄存器（按hart索引）
// 每个hart的使能寄存器在基地址0x2080处，每个hart间隔0x100
#define PLIC_SENABLE(hart) (PLIC + 0x2080 + (hart) * 0x100)

// S模式优先级阈值寄存器（按hart索引）
// 每个hart的阈值寄存器在基地址0x201000处，每个hart间隔0x2000
#define PLIC_SPRIORITY(hart) (PLIC + 0x201000 + (hart) * 0x2000)

// S模式claim/complete寄存器（按hart索引）
// claim和complete使用同一个寄存器
// 读取：获取pending的最高优先级中断号（claim）
// 写入：通知中断处理完成（complete）
#define PLIC_SCLAIM(hart) (PLIC + 0x201004 + (hart) * 0x2000)

// ============================================================
// CLINT (Core Local Interruptor) 定义
// ============================================================
/*
 * CLINT内存布局：
 * 
 * 0x02000000: MSIP寄存器（机器模式软件中断）
 * 0x02004000: MTIMECMP寄存器（每个hart一个，64位）
 * 0x0200BFF8: MTIME寄存器（全局时间计数器，64位）
 * 
 * 定时器中断机制：
 * - mtime是一个单调递增的64位计数器
 * - 每个hart有自己的mtimecmp寄存器
 * - 当mtime >= mtimecmp[hart]时，触发该hart的定时器中断
 */

#define CLINT       0x2000000L     // CLINT基地址

// MTIMECMP寄存器地址（每个hart一个）
// 用于设置下一次定时器中断的时间
#define CLINT_MTIMECMP(hartid) (CLINT + 0x4000 + 8 * (hartid))

// MTIME寄存器地址（全局共享）
// 存储当前时间计数
#define CLINT_MTIME (CLINT + 0xBFF8)

#endif /* __MEMLAYOUT_H__ */
