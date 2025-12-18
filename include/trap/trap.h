/*
 * trap.h - 陷阱处理接口定义
 * 
 * 本文件定义了内核陷阱处理的公共接口
 */
#ifndef __TRAP_H__
#define __TRAP_H__

#include "common.h"
#include <stdint.h>

// ============================================================
// 陷阱初始化函数
// ============================================================

/*
 * trapinit - 全局陷阱初始化
 * 功能：初始化时钟锁等全局资源
 * 调用时机：系统启动时由hart0调用一次
 */
void trapinit(void);

/*
 * trapinithart - 每个hart的陷阱初始化
 * 功能：设置stvec指向kernelvec
 * 调用时机：每个hart启动时调用
 */
void trapinithart(void);

// ============================================================
// PLIC接口函数
// ============================================================

/*
 * plicinit - PLIC全局初始化
 * 功能：设置外设IRQ优先级
 */
void plicinit(void);

/*
 * plicinithart - PLIC per-hart初始化
 * 功能：启用该hart的中断使能位
 */
void plicinithart(void);

/*
 * plic_claim - 获取pending的中断号
 * 返回：IRQ号，0表示无中断
 */
int plic_claim(void);

/*
 * plic_complete - 通知中断处理完成
 * 参数：irq - 已完成的中断号
 */
void plic_complete(int irq);

// ============================================================
// 中断处理函数
// ============================================================

/*
 * kerneltrap - 内核陷阱处理主入口
 * 功能：处理内核模式下的中断和异常
 */
void kerneltrap(void);

/*
 * devintr - 设备中断识别
 * 返回：2=定时器，1=其他设备，0=异常
 */
int devintr(void);

/*
 * clockintr - 时钟中断处理
 * 功能：递增ticks计数
 */
void clockintr(void);

/*
 * handle_exception - 异常处理入口
 * 功能：根据scause分发异常处理
 */
void handle_exception(void);

// ============================================================
// 时钟相关接口
// ============================================================

/*
 * get_ticks - 获取当前时钟计数
 * 返回：当前ticks值
 */
uint32_t get_ticks(void);

/*
 * set_ticks_print_limit - 设置tick打印限制
 * 参数：limit - 最大打印次数，0表示不限制
 */
void set_ticks_print_limit(int limit);

// ============================================================
// 全局变量声明
// ============================================================

// 系统时钟计数器
extern volatile uint32_t ticks;

// tick打印限制
extern int ticks_print_limit;

#endif /* __TRAP_H__ */
