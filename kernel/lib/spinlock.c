#include "lib/lock.h"
#include "riscv.h"

extern void panic(const char* s);

/*
 * 轻量级自旋锁实现
 *
 * - push_off/pop_off 通过嵌套计数屏蔽中断，保证持锁期间不会被打断。
 * - spinlock_acquire/spinlock_release 直接复用 RISC-V 原子指令，适合单核/多核场景。
 * - lk->cpuid 记录持锁者，便于定位递归加锁等错误。
 */

static int ncli = 0;
static int intena = 0;

// 使用静态函数避免与 sync/spinlock.c 中的 push_off/pop_off 冲突
// 注意：这个实现使用全局变量，与 sync/spinlock.c 中基于 CPU 结构体的实现不同
static void lib_push_off(void)
{
    uint64 old = r_sstatus();
    intr_off();
    if (ncli == 0) {
        intena = (old & SSTATUS_SIE) != 0;
    }
    ncli += 1;
}

static void lib_pop_off(void)
{
    if (r_sstatus() & SSTATUS_SIE)
        panic("pop_off - interruptible");

    if (--ncli < 0)
        panic("pop_off - ncli < 0");

    if (ncli == 0 && intena)
        intr_on();
}

static inline int cur_cpuid(void)
{
    return (int)r_tp();
}

bool spinlock_holding(spinlock_t *lk)
{
    return lk->locked && lk->cpuid == cur_cpuid();
}

void spinlock_init(spinlock_t *lk, char *name)
{
    lk->locked = 0;
    lk->name = name;
    lk->cpuid = -1;
}

void spinlock_acquire(spinlock_t *lk)
{
    lib_push_off();
    if (spinlock_holding(lk))
        panic("acquire");

    while (__sync_lock_test_and_set(&lk->locked, 1) != 0) { }

    __sync_synchronize();
    lk->cpuid = cur_cpuid();
}

void spinlock_release(spinlock_t *lk)
{
    if (!spinlock_holding(lk))
        panic("release");

    lk->cpuid = -1;
    __sync_synchronize();
    __sync_lock_release(&lk->locked);

    lib_pop_off();
}

