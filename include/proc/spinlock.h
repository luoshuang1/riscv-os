/*
 * spinlock.h - 自旋锁定义
 * 
 * 实验5：进程管理与调度
 * 
 * 自旋锁是最基本的互斥原语，用于保护临界区
 * 适用于锁持有时间短、不希望让出CPU的场景
 */

#ifndef __SPINLOCK_H__
#define __SPINLOCK_H__

#include "common.h"

/* 前向声明 */
struct cpu;

/* ========== 自旋锁结构体 ========== */
/*
 * 自旋锁
 * 
 * 使用原子操作实现互斥
 * 获取锁失败时自旋等待（忙等待）
 */
struct spinlock {
    uint locked;        // 锁状态：0表示未锁定，1表示已锁定
    
    /* 调试信息 */
    char *name;         // 锁名称（用于调试）
    struct cpu *cpu;    // 持有锁的CPU（用于检测）
};

/* ========== 函数声明 ========== */

/*
 * initlock - 初始化自旋锁
 * 参数：lk - 锁指针，name - 锁名称（调试用）
 */
void initlock(struct spinlock *lk, char *name);

/*
 * acquire - 获取自旋锁
 * 参数：lk - 锁指针
 * 
 * 如果锁被其他CPU持有，则自旋等待
 * 获取锁时会关闭中断，防止死锁
 */
void acquire(struct spinlock *lk);

/*
 * release - 释放自旋锁
 * 参数：lk - 锁指针
 * 
 * 释放锁并恢复中断状态
 */
void release(struct spinlock *lk);

/*
 * holding - 检查当前CPU是否持有锁
 * 参数：lk - 锁指针
 * 返回：1表示持有，0表示未持有
 */
int holding(struct spinlock *lk);

/*
 * push_off - 嵌套关闭中断
 * 
 * 与pop_off配对使用
 * 支持嵌套调用，只有最外层的pop_off才会开启中断
 */
void push_off(void);

/*
 * pop_off - 嵌套恢复中断
 * 
 * 与push_off配对使用
 */
void pop_off(void);

#endif /* __SPINLOCK_H__ */

