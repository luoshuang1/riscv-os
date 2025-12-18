/*
 * proc.h - 进程管理数据结构定义
 * 
 * 实验5：进程管理与调度
 * 
 * 包含：
 * - struct context: 上下文切换保存的寄存器
 * - struct cpu: CPU状态结构
 * - struct proc: 进程控制块（PCB）
 * - struct trapframe: 陷阱帧（用户态寄存器保存）
 * - enum procstate: 进程状态枚举
 */

#ifndef __PROC_H__
#define __PROC_H__

#include "common.h"
#include "proc/spinlock.h"  // 包含完整的 spinlock 定义

/* ========== 系统参数配置 ========== */
#define NCPU    8       // 最大CPU数量
#define NPROC   64      // 最大进程数量

/* ========== 上下文结构体 ========== */
/*
 * 上下文切换保存的寄存器
 * 
 * swtch()函数在进程切换时保存/恢复这些寄存器
 * 只保存被调用者保存寄存器（callee-saved），
 * 调用者保存寄存器由C调用约定保证已保存
 */
struct context {
    uint64 ra;      // 返回地址
    uint64 sp;      // 栈指针
    
    // callee-saved registers (s0-s11)
    uint64 s0;
    uint64 s1;
    uint64 s2;
    uint64 s3;
    uint64 s4;
    uint64 s5;
    uint64 s6;
    uint64 s7;
    uint64 s8;
    uint64 s9;
    uint64 s10;
    uint64 s11;
};

/* ========== CPU结构体 ========== */
/*
 * 每个CPU核心的状态信息
 * 
 * 系统中每个CPU都有一个对应的cpu结构体
 * 记录当前运行的进程、调度器上下文、中断状态等
 */
struct cpu {
    struct proc *proc;          // 当前运行的进程（如果有的话）
    struct context context;     // 调度器上下文，swtch()切换到此进入scheduler()
    int noff;                   // push_off()嵌套深度
    int intena;                 // push_off()前中断是否使能
};

/* ========== 进程状态枚举 ========== */
/*
 * 进程状态转换：
 * 
 * UNUSED -> USED: allocproc()分配进程表项
 * USED -> RUNNABLE: fork()/userinit()初始化完成
 * RUNNABLE -> RUNNING: scheduler()选中运行
 * RUNNING -> RUNNABLE: yield()主动让出或时钟中断抢占
 * RUNNING -> SLEEPING: sleep()等待条件
 * SLEEPING -> RUNNABLE: wakeup()唤醒
 * RUNNING -> ZOMBIE: exit()终止
 * ZOMBIE -> UNUSED: wait()回收资源
 */
enum procstate { 
    UNUSED,     // 未使用，可分配
    USED,       // 已分配，初始化中
    SLEEPING,   // 睡眠等待条件
    RUNNABLE,   // 就绪，等待调度
    RUNNING,    // 正在运行
    ZOMBIE      // 已终止，等待回收
};

/* ========== 进程控制块（PCB）========== */
/*
 * 进程的完整状态信息
 * 
 * 字段分类：
 * 1. 需要锁保护的字段（被调度器或其他进程并发访问）
 * 2. 只被本进程访问的字段（不需要额外保护）
 */
struct proc {
    /* === 需要锁保护的字段 === */
    struct spinlock lock;       // 保护进程状态的锁
    int pid;                    // 进程ID
    int killed;                 // 非零表示已被标记为待杀死
    enum procstate state;       // 进程状态
    void *chan;                 // 非零时表示正在等待的条件变量
    int xstate;                 // 退出状态（供父进程wait获取）
    
    /* === 持有wait_lock时访问 === */
    struct proc *parent;        // 父进程指针
    
    /* === 只有本进程访问的字段 === */
    uint64 sz;                  // 进程内存大小（字节）
    uint64 *pagetable;          // 用户页表（物理地址）
    struct trapframe *trapframe;// 陷阱帧（保存用户态寄存器）
    struct context context;     // 进程上下文（swtch保存的寄存器）
    uint64 kernel_stack;        // 内核栈虚拟地址
    char name[16];              // 进程名称（调试用）
    
    /* === 共享内存相关字段 === */
    struct {
        int key;                // 共享内存键值（-1表示未使用）
        uint64 va;              // 映射的虚拟地址
        int npages;             // 页数
    } shms[4];                  // 每个进程最多4个共享内存段
};

/* ========== 陷阱帧结构体 ========== */
/*
 * 保存用户态到内核态切换时的完整寄存器状态
 * 
 * 前5个字段是内核信息，用于trampoline代码：
 * - kernel_satp: 内核页表地址
 * - kernel_sp: 内核栈顶
 * - kernel_trap: usertrap()地址
 * - epc: 用户程序计数器
 * - kernel_hartid: hart ID
 * 
 * 后续字段是用户态寄存器的保存区
 */
struct trapframe {
    /*   0 */ uint64 kernel_satp;   // 内核页表
    /*   8 */ uint64 kernel_sp;     // 进程内核栈顶
    /*  16 */ uint64 kernel_trap;   // usertrap()函数地址
    /*  24 */ uint64 epc;           // 保存的用户程序计数器
    /*  32 */ uint64 kernel_hartid; // 保存的内核tp寄存器
    
    /* 用户态寄存器 */
    /*  40 */ uint64 ra;
    /*  48 */ uint64 sp;
    /*  56 */ uint64 gp;
    /*  64 */ uint64 tp;
    /*  72 */ uint64 t0;
    /*  80 */ uint64 t1;
    /*  88 */ uint64 t2;
    /*  96 */ uint64 s0;
    /* 104 */ uint64 s1;
    /* 112 */ uint64 a0;
    /* 120 */ uint64 a1;
    /* 128 */ uint64 a2;
    /* 136 */ uint64 a3;
    /* 144 */ uint64 a4;
    /* 152 */ uint64 a5;
    /* 160 */ uint64 a6;
    /* 168 */ uint64 a7;
    /* 176 */ uint64 s2;
    /* 184 */ uint64 s3;
    /* 192 */ uint64 s4;
    /* 200 */ uint64 s5;
    /* 208 */ uint64 s6;
    /* 216 */ uint64 s7;
    /* 224 */ uint64 s8;
    /* 232 */ uint64 s9;
    /* 240 */ uint64 s10;
    /* 248 */ uint64 s11;
    /* 256 */ uint64 t3;
    /* 264 */ uint64 t4;
    /* 272 */ uint64 t5;
    /* 280 */ uint64 t6;
};

/* ========== 全局变量声明 ========== */
extern struct cpu cpus[NCPU];
extern struct proc proc[NPROC];

/* ========== 函数声明 ========== */

/* CPU相关函数 */
int cpuid(void);                    // 获取当前CPU ID
struct cpu* mycpu(void);            // 获取当前CPU结构体
struct proc* myproc(void);          // 获取当前进程

/* 进程管理函数 */
void procinit(void);                // 初始化进程表
void userinit(void);                // 创建第一个用户进程
struct proc* allocproc(void);       // 分配进程结构
int fork(void);                     // 创建子进程
void exit(int status);              // 终止当前进程
int wait(uint64 addr);              // 等待子进程终止
int getpid(void);                   // 获取进程ID
int killed(struct proc *p);         // 检查进程是否被标记杀死
void setkilled(struct proc *p);     // 标记进程为待杀死
int growproc(int n);                // 扩展/收缩进程内存

/* 调度函数 */
void scheduler(void);               // 调度器主循环
void yield(void);                   // 主动让出CPU
void sched(void);                   // 切换到调度器

/* 同步函数 */
void sleep(void *chan, struct spinlock *lk);  // 睡眠等待条件
void wakeup(void *chan);            // 唤醒等待的进程

/* 调试函数 */
void procdump(void);                // 打印进程表状态
const char* procstate_name(enum procstate state);  // 获取状态名称

/* 上下文切换（汇编实现）*/
void swtch(struct context *old, struct context *new);

#endif /* __PROC_H__ */
