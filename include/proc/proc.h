#ifndef __PROC_H__
#define __PROC_H__

#include "common.h"

// 页表类型定义
typedef uint64* pgtbl_t;

// context 定义
typedef struct context {
    uint64 ra; // 返回地址
    uint64 sp; // 栈指针

    // callee-saved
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
} context_t;

// trapframe 定义
typedef struct trapframe {
    /*   0 */ uint64 kernel_satp;   // kernel page table
    /*   8 */ uint64 kernel_sp;     // top of process's kernel stack
    /*  16 */ uint64 kernel_trap;   // usertrap()
    /*  24 */ uint64 epc;           // saved user program counter
    /*  32 */ uint64 kernel_hartid; // saved kernel tp
    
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
} trapframe_t;

// 进程状态
#define PROC_STATE_UNUSED    0
#define PROC_STATE_RUNNABLE  1
#define PROC_STATE_RUNNING   2
#define PROC_STATE_SLEEPING  3
#define PROC_STATE_ZOMBIE    4

#ifndef NPROC
#define NPROC 64
#endif

// 进程定义
typedef struct proc {
    int pid;                 // 标识符
    int state;               // 进程状态
    int exit_state;          // 退出状态

    struct proc* parent;     // 父进程

    pgtbl_t pgtbl;           // 用户态页表（内核线程不使用）
    uint64 heap_top;         // 用户堆顶(以字节为单位)
    uint64 ustack_pages;     // 用户栈占用的页面数量
    trapframe_t* tf;         // 用户态内核态切换时的运行环境暂存空间

    uint64 kstack;           // 内核栈的虚拟地址
    context_t ctx;           // 内核态进程上下文
    
    struct mmap_region* mmap; // mmap区域链表
} proc_t;

// 进程管理接口（内核线程用）
void     proc_init(void);
int      create_process(void (*entry)(void));
void     proc_exit(int status) __attribute__((noreturn));
int      wait_process(int *status);
void     scheduler(void) __attribute__((noreturn));
void     yield(void);

// 仍保留的用户态相关接口
void     proc_make_first();                      // 创建第一个进程并切换到它执行
pgtbl_t  proc_pgtbl_init(uint64 trapframe);      // 进程页表的初始化和基本映射

#endif