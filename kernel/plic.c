/*
 * plic.c - PLIC (Platform Level Interrupt Controller) 驱动
 * 
 * 功能概述：
 * PLIC是RISC-V系统中用于管理外部中断的硬件控制器。
 * 它负责收集来自各种外设的中断请求，并将它们路由到合适的CPU核心。
 * 
 * PLIC特性：
 * - 支持多个中断源（每个外设一个IRQ号）
 * - 支持中断优先级（0=禁用，1-7=优先级）
 * - 支持多核心中断分发
 * - 支持中断claim/complete机制
 * 
 * PLIC内存映射布局（基于QEMU virt机器）：
 * 0x0C000000: 中断源优先级寄存器
 * 0x0C001000: 中断pending位
 * 0x0C002000: hart0 M模式中断使能
 * 0x0C002080: hart0 S模式中断使能
 * 0x0C200000: hart0 M模式优先级阈值和claim
 * 0x0C201000: hart0 S模式优先级阈值和claim
 * 
 * 中断处理流程：
 * 1. 外设触发中断 -> PLIC pending位置1
 * 2. PLIC根据优先级选择最高优先级中断
 * 3. CPU通过claim寄存器获取中断号
 * 4. CPU处理中断
 * 5. CPU通过complete寄存器通知PLIC处理完成
 */

#include "common.h"
#include "riscv.h"
#include "memlayout.h"

// ============================================================
// PLIC全局初始化
// ============================================================
/*
 * plicinit - 初始化PLIC中断优先级
 * 
 * 功能：为需要的外设IRQ设置非零优先级
 * 调用时机：系统启动时由hart0调用一次
 * 
 * 注意：
 * - 优先级为0表示中断被禁用
 * - 必须设置非零优先级才能使中断生效
 * - 较高的优先级值表示更高的优先级
 * 
 * 支持的外设：
 * - UART0 (IRQ 10): 串口中断，用于控制台输入
 * - VIRTIO0 (IRQ 1): 虚拟IO设备，用于磁盘访问
 */
void plicinit(void)
{
    // 为UART0设置优先级为1（最低非零优先级）
    // PLIC基地址 + IRQ号*4 = 该IRQ的优先级寄存器
    *(uint32*)(PLIC + UART0_IRQ * 4) = 1;
    
    // 为VIRTIO0设置优先级为1
    *(uint32*)(PLIC + VIRTIO0_IRQ * 4) = 1;
}

// ============================================================
// PLIC per-hart初始化
// ============================================================
/*
 * plicinithart - 为当前CPU核心初始化PLIC
 * 
 * 功能：
 * 1. 启用该hart的S模式中断使能位
 * 2. 设置该hart的S模式优先级阈值
 * 
 * 调用时机：每个hart启动时调用
 * 
 * 中断使能寄存器：
 * - 每个bit对应一个IRQ
 * - bit为1表示该IRQ可以触发该hart的中断
 * 
 * 优先级阈值：
 * - 只有优先级 > 阈值的中断才会被处理
 * - 设置为0表示接受所有非零优先级的中断
 */
void plicinithart(void)
{
    int hart = r_tp();  // 获取当前hart ID
    
    // 为该hart的S模式设置中断使能位
    // PLIC_SENABLE返回该hart的S模式使能寄存器地址
    // 启用UART0和VIRTIO0的中断
    *(uint32*)PLIC_SENABLE(hart) = (1 << UART0_IRQ) | (1 << VIRTIO0_IRQ);
    
    // 设置该hart的S模式优先级阈值为0
    // 这样所有优先级>0的中断都会被处理
    *(uint32*)PLIC_SPRIORITY(hart) = 0;
}

// ============================================================
// PLIC中断claim
// ============================================================
/*
 * plic_claim - 获取当前pending的最高优先级中断
 * 
 * 功能：
 * 读取claim寄存器获取需要处理的中断号。
 * 读取操作同时会清除该中断的pending状态。
 * 
 * 返回值：
 * - 非零：需要处理的IRQ号
 * - 零：没有pending的中断
 * 
 * PLIC claim机制：
 * 1. CPU读取claim寄存器
 * 2. PLIC返回最高优先级的pending中断号
 * 3. PLIC自动清除该中断的pending位
 * 4. 该中断被标记为"正在处理"状态
 * 
 * 注意：在complete之前，同一IRQ不会再次触发
 */
int plic_claim(void)
{
    int hart = r_tp();  // 获取当前hart ID
    
    // 读取该hart的S模式claim寄存器
    // PLIC_SCLAIM返回claim寄存器地址
    int irq = *(uint32*)PLIC_SCLAIM(hart);
    
    return irq;
}

// ============================================================
// PLIC中断complete
// ============================================================
/*
 * plic_complete - 通知PLIC中断处理完成
 * 
 * 参数：irq - 已处理完成的中断号
 * 
 * 功能：
 * 通过写入complete寄存器，通知PLIC该中断已处理完毕。
 * 
 * 处理流程：
 * 1. CPU将处理完的IRQ号写入complete寄存器
 * 2. PLIC标记该IRQ为"已完成"状态
 * 3. 该IRQ可以再次触发中断
 * 
 * 注意：
 * - 必须在中断处理完成后调用
 * - 写入的IRQ号必须与之前claim返回的一致
 * - 如果不调用complete，该IRQ将无法再次触发
 */
void plic_complete(int irq)
{
    int hart = r_tp();  // 获取当前hart ID
    
    // 将已完成的IRQ号写入complete寄存器
    // claim和complete使用同一个寄存器地址
    *(uint32*)PLIC_SCLAIM(hart) = irq;
}

