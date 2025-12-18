#include "lib/print.h"
#include "lib/str.h"
#include "lib/lock.h"
#include "mem/pmem.h"
#include "mem/vmem.h"
#include "proc/cpu.h"
#include "proc/initcode.h"
#include "memlayout.h"
#include "riscv.h"

// in trampoline.S
extern char trampoline[];

// in swtch.S
extern void swtch(context_t* old, context_t* new);

// in trap_user.c
extern void trap_user_handler();
extern void trap_user_return();


// 内核线程调度所需的进程表
proc_t procs[NPROC];
static spinlock_t proc_lock;
static int next_pid = 1;

// 第一个进程
static proc_t proczero;

static proc_t* alloc_proc(void)
{
    for(int i = 0; i < NPROC; i++) {
        if(procs[i].state == PROC_STATE_UNUSED) {
            return &procs[i];
        }
    }
    return NULL;
}

void proc_init(void)
{
    spinlock_init(&proc_lock, "proc_lock");
    for(int i = 0; i < NPROC; i++) {
        memset(&procs[i], 0, sizeof(proc_t));
        procs[i].state = PROC_STATE_UNUSED;
    }
    next_pid = 1;
}

static void free_kstack(proc_t *p)
{
    if(p->kstack) {
        pmem_free(p->kstack, true);
        p->kstack = 0;
    }
}

int create_process(void (*entry)(void))
{
    push_off();
    proc_t *p = alloc_proc();
    if(!p){
        pop_off();
        return -1;
    }

    memset(p, 0, sizeof(proc_t));
    p->pid = next_pid++;
    p->parent = myproc();

    // 内核线程使用内核栈与上下文
    uint64 kpa = (uint64)pmem_alloc(true);
    if(kpa == 0){
        pop_off();
        return -1;
    }
    memset((void*)kpa, 0, PGSIZE);
    p->kstack = kpa;
    p->ctx.ra = (uint64)entry;
    p->ctx.sp = p->kstack + PGSIZE;

    p->state = PROC_STATE_RUNNABLE;
    pop_off();
    return p->pid;
}

void yield(void)
{
    proc_t *p = myproc();
    if(!p) return;
    push_off();
    p->state = PROC_STATE_RUNNABLE;
    cpu_t *c = mycpu();
    swtch(&p->ctx, &c->ctx);
    pop_off();
}

void proc_exit(int status)
{
    proc_t *p = myproc();
    if(!p) panic("proc_exit: no current proc");
    p->exit_state = status;
    p->state = PROC_STATE_ZOMBIE;
    cpu_t *c = mycpu();
    c->proc = NULL;
    // 切换回调度器
    swtch(&p->ctx, &c->ctx);
    panic("proc_exit: should not return");
    __builtin_unreachable();
}

int wait_process(int *status)
{
    proc_t *cur = myproc();
    for(;;){
        int havekids = 0;
        for(int i = 0; i < NPROC; i++){
            proc_t *p = &procs[i];
            if(p->parent != cur) continue;
            havekids = 1;
            if(p->state == PROC_STATE_ZOMBIE){
                if(status) *status = p->exit_state;
                int pid = p->pid;
                free_kstack(p);
                memset(p, 0, sizeof(proc_t));
                p->state = PROC_STATE_UNUSED;
                return pid;
            }
        }
        if(!havekids) return -1;
        yield();
    }
}

void scheduler(void)
{
    cpu_t *c = mycpu();
    for(;;){
        for(int i = 0; i < NPROC; i++){
            proc_t *p = &procs[i];
            if(p->state != PROC_STATE_RUNNABLE) continue;
            p->state = PROC_STATE_RUNNING;
            c->proc = p;
            swtch(&c->ctx, &p->ctx);
            // 归来时进程已yield/exit
            if(p->state == PROC_STATE_ZOMBIE){
                // 不在这里清理，由wait完成
                c->proc = NULL;
            }
        }
    }
}

// 获得一个初始化过的用户页表
// 完成了trapframe 和 trampoline 的映射
pgtbl_t proc_pgtbl_init(uint64 trapframe)
{
    pgtbl_t pgtbl;
    uint64 page;
    
    // 分配一个空的页表（内核空间）
    page = (uint64)pmem_alloc(true);
    if(page == 0) {
        return 0;
    }
    pgtbl = (pgtbl_t)page;
    memset((void*)pgtbl, 0, PGSIZE);
    
    // 映射 trampoline 页（用户态和内核态共享的跳板代码）
    // 映射到用户地址空间的最高处，不设置 PTE_U（用户不可访问）
    vm_mappages(pgtbl, TRAMPOLINE, (uint64)trampoline, PGSIZE, PTE_R | PTE_X);
    
    // 映射 trapframe 页（用于保存用户态寄存器）
    // 映射到 TRAMPOLINE 下面一页
    vm_mappages(pgtbl, TRAPFRAME, trapframe, PGSIZE, PTE_R | PTE_W);
    
    return pgtbl;
}

/*
    第一个用户态进程的创建
    它的代码和数据位于initcode.h的initcode数组

    第一个进程的用户地址空间布局:
    trapoline   (1 page)
    trapframe   (1 page)
    ustack      (1 page)
    .......
                        <--heap_top
    code + data (1 page)
    empty space (1 page) 最低的4096字节 不分配物理页，同时不可访问
*/
void proc_make_first()
{
    uint64 page;
    
    printf("[proc_make_first] Starting...\n");
    
    // 显式初始化 proczero 结构为 0（重要！）
    memset(&proczero, 0, sizeof(proc_t));
    
    // pid 设置
    proczero.pid = 0;
    
    // 分配 trapframe 物理页（内核空间）
    page = (uint64)pmem_alloc(true);
    assert(page != 0, "proc_make_first: trapframe alloc failed\n");
    proczero.tf = (trapframe_t*)page;
    memset(proczero.tf, 0, PGSIZE);
    
    // pagetable 初始化（包括 trampoline 和 trapframe 的映射）
    proczero.pgtbl = proc_pgtbl_init((uint64)proczero.tf);
    assert(proczero.pgtbl != 0, "proc_make_first: pgtbl init failed\n");
    
    // data + code 映射（从地址 PGSIZE 开始，避开最低的 4096 字节）（用户空间）
    assert(initcode_len <= PGSIZE, "proc_make_first: initcode too big\n");
    page = (uint64)pmem_alloc(false);
    assert(page != 0, "proc_make_first: code page alloc failed\n");
    memset((void*)page, 0, PGSIZE);
    // 将 initcode 复制到这个页面
    memmove((void*)page, (void*)initcode, initcode_len);
    // 映射代码页，从虚拟地址 PGSIZE 开始
    vm_mappages(proczero.pgtbl, PGSIZE, page, PGSIZE, PTE_R | PTE_W | PTE_X | PTE_U);
    
    // 设置 heap_top（代码页之后）
    proczero.heap_top = 2 * PGSIZE;
    
    // ustack 映射 + 设置 ustack_pages（用户空间）
    page = (uint64)pmem_alloc(false);
    assert(page != 0, "proc_make_first: ustack alloc failed\n");
    memset((void*)page, 0, PGSIZE);
    // 用户栈在 heap_top 之上
    vm_mappages(proczero.pgtbl, proczero.heap_top, page, PGSIZE, PTE_R | PTE_W | PTE_U);
    proczero.ustack_pages = 1;
    
    // tf 字段设置
    proczero.tf->epc = PGSIZE;  // 用户程序从 PGSIZE 处开始执行
    proczero.tf->sp = proczero.heap_top + PGSIZE;  // 用户栈指针指向栈顶（向下增长）
    
    // 内核字段设置（内核栈）
    // 使用在 kvm_init() 中分配并映射的内核栈
    proczero.kstack = KSTACK(0);  // 内核栈虚拟地址
    
    proczero.tf->kernel_satp = r_satp();  // 内核页表
    proczero.tf->kernel_sp = proczero.kstack + PGSIZE;  // 内核栈顶
    proczero.tf->kernel_trap = (uint64)trap_user_handler;  // 用户态 trap 处理函数
    proczero.tf->kernel_hartid = r_tp();  // 当前 CPU ID
    
    // 设置进程上下文，准备第一次调度
    memset(&proczero.ctx, 0, sizeof(context_t));
    proczero.ctx.ra = (uint64)trap_user_return;  // 返回到用户态
    proczero.ctx.sp = proczero.kstack + PGSIZE;  // 内核栈顶
    
    printf("DEBUG 1: Before mycpu()->proc assignment\n");
    // 设置当前 CPU 的进程指针
    cpu_t* cpu = mycpu();
    printf("DEBUG 2: mycpu() returned, cpu=%p\n", cpu);
    cpu->proc = &proczero;
    printf("DEBUG 3: After assignment\n");
    
    // 上下文切换：从内核调度器切换到第一个用户进程
    printf("Switching to proczero (first user process)...\n");
    printf("  ctx.ra = 0x%lx, ctx.sp = 0x%lx\n", proczero.ctx.ra, proczero.ctx.sp);
    printf("  About to call swtch()...\n");
    swtch(&(cpu->ctx), &(proczero.ctx));
    
    // 这里不应该被执行到，因为 swtch() 切换到了 trap_user_return
    printf("ERROR: Returned from swtch()! This should not happen.\n");
    while(1);
}
