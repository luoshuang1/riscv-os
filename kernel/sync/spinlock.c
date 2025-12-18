/*
 * spinlock.c - 自旋锁实现
 * 
 * 实验5：进程管理与调度
 * 
 * 功能概述：
 * - initlock: 初始化自旋锁
 * - acquire: 获取锁（自旋等待）
 * - release: 释放锁
 * - holding: 检查是否持有锁
 * - push_off/pop_off: 中断嵌套管理
 * 
 * 实现要点：
 * - 使用原子操作确保互斥
 * - 获取锁时关闭中断，防止死锁
 * - 支持嵌套锁获取
 */

#include "proc/spinlock.h"
#include "proc/proc.h"
#include "riscv.h"
#include "printf.h"

/* ========== 自旋锁基本操作 ========== */

/*
 * initlock - 初始化自旋锁
 */
void
initlock(struct spinlock *lk, char *name)
{
    lk->name = name;
    lk->locked = 0;
    lk->cpu = 0;
}

/*
 * acquire - 获取自旋锁
 * 
 * 实现原理：
 * 1. 关闭中断（防止持有锁时被中断，导致死锁）
 * 2. 使用原子操作尝试获取锁
 * 3. 如果锁被占用，自旋等待
 * 4. 获取成功后记录持有者信息
 */
void
acquire(struct spinlock *lk)
{
    // 关闭中断（嵌套计数）
    push_off();
    
    // 检查是否重复获取同一把锁（会死锁）
    if(holding(lk)) {
        printf("acquire: already holding lock %s\n", lk->name);
        while(1);
    }
    
    // 原子地测试并设置locked
    // __sync_lock_test_and_set 是GCC内置原子操作
    // 原子地将lk->locked设为1，并返回旧值
    // 如果旧值是0，表示成功获取锁
    // 如果旧值是1，表示锁被占用，继续自旋
    while(__sync_lock_test_and_set(&lk->locked, 1) != 0)
        ;
    
    // 内存屏障
    // 确保临界区的内存操作不会被重排到获取锁之前
    __sync_synchronize();
    
    // 记录持有者信息（用于调试）
    lk->cpu = mycpu();
}

/*
 * release - 释放自旋锁
 */
void
release(struct spinlock *lk)
{
    // 检查是否持有锁
    if(!holding(lk)) {
        printf("release: not holding lock %s\n", lk->name);
        while(1);
    }
    
    // 清除持有者信息
    lk->cpu = 0;
    
    // 内存屏障
    // 确保临界区的内存操作不会被重排到释放锁之后
    __sync_synchronize();
    
    // 原子地释放锁
    // __sync_lock_release 原子地将lk->locked设为0
    __sync_lock_release(&lk->locked);
    
    // 恢复中断状态
    pop_off();
}

/*
 * holding - 检查当前CPU是否持有锁
 * 
 * 中断必须关闭
 */
int
holding(struct spinlock *lk)
{
    int r;
    r = (lk->locked && lk->cpu == mycpu());
    return r;
}

/* ========== 中断嵌套管理 ========== */

/*
 * push_off - 嵌套关闭中断
 * 
 * 每次调用noff加1
 * 第一次调用时记录原来的中断状态
 */
void
push_off(void)
{
    int old = intr_get();  // 获取当前中断状态
    
    intr_off();  // 关闭中断
    
    // 第一次push_off时记录原始中断状态
    if(mycpu()->noff == 0)
        mycpu()->intena = old;
    
    mycpu()->noff += 1;
}

/*
 * pop_off - 嵌套恢复中断
 * 
 * 每次调用noff减1
 * 只有当noff减为0且原来是开中断时，才真正开启中断
 */
void
pop_off(void)
{
    struct cpu *c = mycpu();
    
    // 应该在关中断状态执行
    if(intr_get()) {
        printf("pop_off: interrupts enabled\n");
        while(1);
    }
    
    // 应该先push_off
    if(c->noff < 1) {
        printf("pop_off: noff < 1\n");
        while(1);
    }
    
    c->noff -= 1;
    
    // 所有锁都释放了，恢复原始中断状态
    if(c->noff == 0 && c->intena)
        intr_on();
}

