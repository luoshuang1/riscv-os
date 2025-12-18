/*
 * proc.c - 进程管理核心实现
 * 
 * 实验5：进程管理与调度
 * 
 * 功能概述：
 * - 进程表管理：procinit, allocproc, freeproc
 * - 进程创建：userinit, fork
 * - 进程终止：exit, wait
 * - 进程调度：scheduler, yield, sched
 * - 进程同步：sleep, wakeup
 * 
 * 数据结构：
 * - proc[NPROC]: 全局进程表
 * - cpus[NCPU]: CPU状态数组
 * - pid_lock: 保护PID分配
 * - wait_lock: 保护wait/exit交互
 */

#include "proc/proc.h"
#include "proc/spinlock.h"
#include "riscv.h"
#include "printf.h"
#include "common.h"

/* ========== 全局变量定义 ========== */

static int nextpid = 1;         // 下一个分配的PID
struct proc *initproc;          // 第一个进程（用于reparent）
struct cpu cpus[NCPU];          // CPU状态数组
struct proc proc[NPROC];        // 进程表

/* 全局锁 */
struct spinlock pid_lock;       // 保护PID分配
struct spinlock wait_lock;      // 保护wait/exit交互

/* ========== 调试开关 ========== */
#define SCHED_DEBUG 0   // 调度器调试
#define PROC_DEBUG  0   // 进程操作调试
#define SYNC_DEBUG  0   // 同步机制调试

/* ========== 外部声明 ========== */
extern void forkret(void);

/* ========== 辅助函数 ========== */

/*
 * procstate_name - 获取进程状态名称
 * 用于调试输出
 */
const char*
procstate_name(enum procstate state)
{
    switch(state) {
        case UNUSED:   return "UNUSED";
        case USED:     return "USED";
        case SLEEPING: return "SLEEPING";
        case RUNNABLE: return "RUNNABLE";
        case RUNNING:  return "RUNNING";
        case ZOMBIE:   return "ZOMBIE";
        default:       return "UNKNOWN";
    }
}

/* ========== CPU相关函数 ========== */

/*
 * cpuid - 获取当前CPU ID
 * 
 * 使用tp寄存器存储hart ID
 * 需要在关中断时调用，防止进程迁移
 */
int
cpuid(void)
{
    int id;
    asm volatile("mv %0, tp" : "=r"(id));
    // 安全检查：确保 CPU ID 在有效范围内
    if (id < 0 || id >= NCPU) {
        // 如果 tp 未初始化，默认返回 0
        return 0;
    }
    return id;
}

/*
 * mycpu - 获取当前CPU结构体
 */
struct cpu*
mycpu(void)
{
    int id = cpuid();
    return &cpus[id];
}

/*
 * myproc - 获取当前运行的进程
 * 
 * 返回当前CPU上正在运行的进程
 * 如果是调度器在运行，返回NULL
 */
struct proc*
myproc(void)
{
    struct cpu *c = mycpu();
    return c->proc;
}

/* ========== 进程表初始化 ========== */

/*
 * procinit - 初始化进程管理子系统
 * 
 * 在系统启动时调用一次
 * 初始化全局锁和进程表
 */
void
procinit(void)
{
    struct proc *p;
    
    // 初始化全局锁
    initlock(&pid_lock, "nextpid");
    initlock(&wait_lock, "wait_lock");
    
    // 初始化每个进程表项
    for(p = proc; p < &proc[NPROC]; p++) {
        initlock(&p->lock, "proc");
        p->state = UNUSED;
        // 注意：内核栈需要在虚拟内存初始化后映射
        p->kernel_stack = 0;
    }
}

/*
 * allocpid - 分配进程ID
 * 
 * 使用pid_lock保护，确保PID唯一
 */
static int
allocpid(void)
{
    int pid;
    
    acquire(&pid_lock);
    pid = nextpid;
    nextpid = nextpid + 1;
    release(&pid_lock);
    
    return pid;
}

/* ========== 进程分配与释放 ========== */

/*
 * allocproc - 分配进程结构
 * 
 * 在进程表中找到UNUSED表项
 * 分配PID和基本资源
 * 
 * 返回：成功返回进程指针（持有锁），失败返回0
 */
struct proc*
allocproc(void)
{
    struct proc *p;
    
    // 遍历进程表寻找空闲表项
    for(p = proc; p < &proc[NPROC]; p++) {
        acquire(&p->lock);
        if(p->state == UNUSED) {
            goto found;
        } else {
            release(&p->lock);
        }
    }
    return 0;

found:
    p->pid = allocpid();
    p->state = USED;
    
    // 初始化上下文
    // 注意：完整版本需要分配trapframe和页表
    // 这里简化处理，只初始化context
    for(int i = 0; i < sizeof(p->context)/sizeof(uint64); i++) {
        ((uint64*)&p->context)[i] = 0;
    }
    
    // 设置初始上下文
    // ra指向forkret，使得第一次调度时进入forkret
    p->context.ra = (uint64)forkret;
    // sp指向内核栈顶（如果有的话）
    // p->context.sp = p->kernel_stack + 4096;
    
    #if PROC_DEBUG
    printf("[PROC] allocproc: pid=%d\n", p->pid);
    #endif
    
    return p;
}

/*
 * freeproc - 释放进程资源
 * 
 * 清理进程占用的所有资源
 * 将进程表项标记为UNUSED
 */
static void
freeproc(struct proc *p)
{
    // 释放trapframe
    if(p->trapframe) {
        // kfree(p->trapframe);
        p->trapframe = 0;
    }
    
    // 释放页表
    if(p->pagetable) {
        // proc_freepagetable(p->pagetable, p->sz);
        p->pagetable = 0;
    }
    
    // 清空进程信息
    p->sz = 0;
    p->pid = 0;
    p->parent = 0;
    p->name[0] = 0;
    p->chan = 0;
    p->killed = 0;
    p->xstate = 0;
    p->state = UNUSED;
}

/* ========== 进程创建 ========== */

/*
 * userinit - 创建第一个用户进程
 * 
 * 系统启动时调用，创建init进程
 * 这是所有用户进程的祖先
 */
void
userinit(void)
{
    struct proc *p = allocproc();
    if(p == 0) {
        printf("userinit: allocproc failed\n");
        while(1);
    }
    
    initproc = p;
    
    // 设置进程名
    p->name[0] = 'i';
    p->name[1] = 'n';
    p->name[2] = 'i';
    p->name[3] = 't';
    p->name[4] = '\0';
    
    // 标记为可运行
    p->state = RUNNABLE;
    
    release(&p->lock);
    
    #if PROC_DEBUG
    printf("[PROC] userinit: created init process pid=%d\n", p->pid);
    #endif
}

/*
 * fork - 创建子进程
 * 
 * 复制当前进程创建新进程
 * 父进程返回子进程PID，子进程返回0
 */
int
fork(void)
{
    int pid;
    struct proc *np;
    struct proc *p = myproc();
    
    if(p == 0) {
        printf("fork: no current process\n");
        return -1;
    }
    
    #if PROC_DEBUG
    printf("[FORK] proc %d calling fork()\n", p->pid);
    #endif
    
    // 分配新进程
    if((np = allocproc()) == 0) {
        #if PROC_DEBUG
        printf("[FORK] allocproc failed\n");
        #endif
        return -1;
    }
    
    // 复制进程信息
    np->sz = p->sz;
    
    // 复制trapframe（如果有的话）
    if(p->trapframe && np->trapframe) {
        *(np->trapframe) = *(p->trapframe);
        np->trapframe->a0 = 0;  // 子进程fork返回0
    }
    
    // 复制进程名
    for(int i = 0; i < 16 && p->name[i]; i++) {
        np->name[i] = p->name[i];
    }
    
    pid = np->pid;
    
    release(&np->lock);
    
    // 设置父子关系
    acquire(&wait_lock);
    np->parent = p;
    release(&wait_lock);
    
    // 标记为可运行
    acquire(&np->lock);
    np->state = RUNNABLE;
    release(&np->lock);
    
    #if PROC_DEBUG
    printf("[FORK] created child pid=%d for parent pid=%d\n", pid, p->pid);
    #endif
    
    return pid;
}

/* ========== 进程终止 ========== */

/*
 * reparent - 过继子进程给init
 * 
 * 当进程退出时，将其子进程过继给init进程
 * 调用者必须持有wait_lock
 */
static void
reparent(struct proc *p)
{
    struct proc *pp;
    
    for(pp = proc; pp < &proc[NPROC]; pp++) {
        if(pp->parent == p) {
            pp->parent = initproc;
            wakeup(initproc);
        }
    }
}

/*
 * exit - 终止当前进程
 * 
 * 将进程状态设为ZOMBIE
 * 唤醒等待的父进程
 * 永不返回
 */
void
exit(int status)
{
    struct proc *p = myproc();
    
    #if PROC_DEBUG
    printf("[EXIT] proc %d exiting with status %d\n", p->pid, status);
    #endif
    
    // init进程不能退出
    if(p == initproc) {
        printf("init exiting - panic\n");
        while(1);
    }
    
    acquire(&wait_lock);
    
    // 过继子进程给init
    reparent(p);
    
    // 唤醒等待的父进程
    wakeup(p->parent);
    
    acquire(&p->lock);
    
    p->xstate = status;
    p->state = ZOMBIE;
    
    release(&wait_lock);
    
    // 切换到调度器，永不返回
    sched();
    
    printf("zombie exit - should not reach here\n");
    while(1);
}

/*
 * wait - 等待子进程终止
 * 
 * 等待一个子进程终止并获取其退出状态
 * 返回子进程PID，如果无子进程返回-1
 */
int
wait(uint64 addr)
{
    struct proc *pp;
    int havekids, pid;
    struct proc *p = myproc();
    
    #if PROC_DEBUG
    printf("[WAIT] proc %d calling wait()\n", p->pid);
    #endif
    
    acquire(&wait_lock);
    
    for(;;) {
        // 扫描子进程
        havekids = 0;
        for(pp = proc; pp < &proc[NPROC]; pp++) {
            if(pp->parent == p) {
                acquire(&pp->lock);
                
                havekids = 1;
                
                // 找到ZOMBIE子进程
                if(pp->state == ZOMBIE) {
                    pid = pp->pid;
                    
                    #if PROC_DEBUG
                    printf("[WAIT] found zombie child %d, xstate=%d\n", pid, pp->xstate);
                    #endif
                    
                    // 如果addr非零，复制退出状态
                    // 这里简化处理，不做内存复制
                    (void)addr;
                    
                    // 释放子进程资源
                    freeproc(pp);
                    release(&pp->lock);
                    release(&wait_lock);
                    return pid;
                }
                
                release(&pp->lock);
            }
        }
        
        // 无子进程
        if(!havekids || killed(p)) {
            #if PROC_DEBUG
            printf("[WAIT] no children, returning -1\n");
            #endif
            release(&wait_lock);
            return -1;
        }
        
        // 等待子进程退出
        #if PROC_DEBUG
        printf("[WAIT] sleeping, waiting for child\n");
        #endif
        sleep(p, &wait_lock);
    }
}

/* ========== 进程调度 ========== */

/*
 * scheduler - 调度器主循环
 * 
 * 每个CPU运行此函数
 * 不断寻找RUNNABLE进程并切换执行
 * 永不返回
 */
void
scheduler(void)
{
    struct proc *p;
    struct cpu *c = mycpu();
    
    c->proc = 0;
    
    for(;;) {
        // 开启中断，允许设备中断
        intr_on();
        
        // 遍历进程表寻找RUNNABLE进程
        for(p = proc; p < &proc[NPROC]; p++) {
            acquire(&p->lock);
            
            if(p->state == RUNNABLE) {
                #if SCHED_DEBUG
                printf("[SCHED] CPU%d: switch to proc %d (%s)\n",
                       cpuid(), p->pid, p->name);
                #endif
                
                p->state = RUNNING;
                c->proc = p;
                
                // 切换到进程上下文
                swtch(&c->context, &p->context);
                
                // 进程让出CPU后回到这里
                c->proc = 0;
                
                #if SCHED_DEBUG
                printf("[SCHED] CPU%d: proc %d yielded, state=%s\n",
                       cpuid(), p->pid, procstate_name(p->state));
                #endif
            }
            
            release(&p->lock);
        }
    }
}

/*
 * yield - 主动让出CPU
 * 
 * 当前进程放弃CPU，允许其他进程运行
 */
void
yield(void)
{
    struct proc *p = myproc();
    
    if(p == 0) return;  // 没有当前进程
    
    acquire(&p->lock);
    p->state = RUNNABLE;
    sched();
    release(&p->lock);
}

/*
 * sched - 切换到调度器
 * 
 * 调用者必须持有p->lock
 * 进程状态必须不是RUNNING
 */
void
sched(void)
{
    int intena;
    struct proc *p = myproc();
    
    if(!holding(&p->lock)) {
        printf("sched: not holding p->lock\n");
        while(1);
    }
    if(mycpu()->noff != 1) {
        printf("sched: locks\n");
        while(1);
    }
    if(p->state == RUNNING) {
        printf("sched: running\n");
        while(1);
    }
    if(intr_get()) {
        printf("sched: interruptible\n");
        while(1);
    }
    
    // 保存中断状态
    intena = mycpu()->intena;
    
    // 切换到调度器上下文
    swtch(&p->context, &mycpu()->context);
    
    // 恢复中断状态
    mycpu()->intena = intena;
}

/*
 * forkret - 新进程的第一个返回点
 * 
 * 新创建的进程第一次被调度时会"返回"到这里
 * 释放进程锁，然后返回用户态
 */
void
forkret(void)
{
    // 释放进程锁（scheduler在切换时获取了锁）
    release(&myproc()->lock);
    
    // 返回用户态（简化版本：直接返回）
    // 完整版本会调用usertrapret()
}

/* ========== 同步原语 ========== */

/*
 * sleep - 睡眠等待条件
 * 
 * 原子地释放锁并在chan上睡眠
 * 被唤醒后重新获取锁
 */
void
sleep(void *chan, struct spinlock *lk)
{
    struct proc *p = myproc();
    
    #if SYNC_DEBUG
    printf("[SLEEP] proc %d sleeping on chan %p\n", p->pid, chan);
    #endif
    
    // 获取进程锁以修改状态
    acquire(&p->lock);
    
    // 释放原来的锁
    release(lk);
    
    // 进入睡眠
    p->chan = chan;
    p->state = SLEEPING;
    
    // 切换到调度器
    sched();
    
    // 被唤醒后清理
    p->chan = 0;
    
    #if SYNC_DEBUG
    printf("[SLEEP] proc %d woke up from chan %p\n", p->pid, chan);
    #endif
    
    // 释放进程锁，重新获取原来的锁
    release(&p->lock);
    acquire(lk);
}

/*
 * wakeup - 唤醒等待的进程
 * 
 * 唤醒所有在chan上睡眠的进程
 */
void
wakeup(void *chan)
{
    struct proc *p;
    
    for(p = proc; p < &proc[NPROC]; p++) {
        if(p != myproc()) {
            acquire(&p->lock);
            if(p->state == SLEEPING && p->chan == chan) {
                #if SYNC_DEBUG
                printf("[WAKEUP] waking proc %d from chan %p\n", p->pid, chan);
                #endif
                p->state = RUNNABLE;
            }
            release(&p->lock);
        }
    }
}

/* ========== 辅助函数 ========== */

/*
 * getpid - 获取当前进程PID
 */
int
getpid(void)
{
    struct proc *p = myproc();
    return p ? p->pid : 0;
}

/*
 * killed - 检查进程是否被标记杀死
 */
int
killed(struct proc *p)
{
    int k;
    
    acquire(&p->lock);
    k = p->killed;
    release(&p->lock);
    
    return k;
}

/*
 * setkilled - 标记进程为待杀死
 */
void
setkilled(struct proc *p)
{
    acquire(&p->lock);
    p->killed = 1;
    release(&p->lock);
}

/*
 * growproc - 扩展或收缩进程内存
 */
int
growproc(int n)
{
    struct proc *p = myproc();
    
    if(p == 0) return -1;
    
    // 简化实现：只更新sz
    if(n > 0) {
        p->sz += n;
    } else if(n < 0) {
        if(p->sz < (uint64)(-n)) {
            return -1;  // 不能收缩到负数
        }
        p->sz += n;
    }
    
    return 0;
}

/*
 * procdump - 打印进程表状态
 * 用于调试
 */
void
procdump(void)
{
    struct proc *p;
    
    printf("\n=== Process Table Dump ===\n");
    printf("PID\tSTATE\t\tNAME\t\tPARENT\n");
    printf("---\t-----\t\t----\t\t------\n");
    
    for(p = proc; p < &proc[NPROC]; p++) {
        if(p->state == UNUSED)
            continue;
        
        int parent_pid = p->parent ? p->parent->pid : -1;
        
        printf("%d\t%s\t\t%s\t\t%d\n",
               p->pid, 
               procstate_name(p->state),
               p->name[0] ? p->name : "-",
               parent_pid);
    }
    printf("==========================\n\n");
}

