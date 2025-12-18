/*
 * trap.c - 内核中断/异常处理核心模块
 * 
 * 功能概述：
 * - trapinit/trapinithart: 初始化时钟锁，为各hart设置stvec=kernelvec
 * - kerneltrap/devintr: 识别外设/软件/时钟中断，或委托异常分发器
 * - handle_exception*: 根据scause打印并panic（当前版本以可观测性为主）
 * - clockintr: 被时钟中断调用，递增ticks计数
 * 
 * RISC-V中断处理流程：
 * 1. 硬件检测到中断/异常
 * 2. 跳转到stvec指向的kernelvec入口
 * 3. kernelvec保存上下文，调用kerneltrap
 * 4. kerneltrap调用devintr识别中断类型
 * 5. 根据中断类型进行相应处理
 * 6. 返回kernelvec恢复上下文，执行sret
 */

#include "common.h"
#include "riscv.h"
#include "trap/trap.h"
#include "printf.h"
#include "memlayout.h"

// ============================================================
// 全局变量定义
// ============================================================

// 时钟计数保护锁（使用简单自旋锁实现）
static volatile int ticks_lock = 0;

// 系统时钟计数器，每次时钟中断递增
volatile uint32_t ticks = 0;

// 控制tick输出的上限，0表示不做输出限制，用于测试时避免刷屏
int ticks_print_limit = 0;

// 调试用的ticker变量
#ifdef TICKER_DEBUG
volatile static int ticker = 1;
#endif

// ============================================================
// 外部声明
// ============================================================

// kernelvec.S中的内核陷阱入口
extern void kernelvec(void);

// ============================================================
// 异常码定义（RISC-V标准）
// ============================================================
#define ECODE_INSTRUCTION_PAGE_FAULT 12  // 指令页错误
#define ECODE_LOAD_PAGE_FAULT 13         // 加载页错误
#define ECODE_STORE_PAGE_FAULT 15        // 存储页错误
#define ECODE_ILLEGAL_INSTRUCTION 2      // 非法指令
#define ECODE_SYSCALL 8                  // 系统调用

// ============================================================
// 简单自旋锁实现（用于保护ticks变量）
// ============================================================

static inline void acquire_tickslock(void) {
    while (__sync_lock_test_and_set(&ticks_lock, 1) != 0) {
        // 自旋等待
    }
    __sync_synchronize();
}

static inline void release_tickslock(void) {
    __sync_synchronize();
    __sync_lock_release(&ticks_lock);
}

// ============================================================
// 陷阱初始化函数
// ============================================================

/*
 * trapinit - 全局陷阱初始化
 * 
 * 功能：初始化时钟锁，准备陷阱处理基础设施
 * 调用时机：系统启动时由hart0调用一次
 * 
 * 注意：CSR设置必须在各hart上单独完成（trapinithart）
 */
void trapinit(void) {
    // 初始化时钟锁（简单实现，已在定义时初始化）
    ticks_lock = 0;
    ticks = 0;
}

/*
 * trapinithart - 每个hart的陷阱初始化
 * 
 * 功能：将S模式陷阱入口指向kernelvec
 * 调用时机：每个hart启动时调用
 * 
 * RISC-V机制：
 * - stvec寄存器保存S模式陷阱处理程序地址
 * - 当S模式发生陷阱时，硬件自动跳转到stvec指向的地址
 */
void trapinithart(void) {
    // 将S模式陷阱入口指向kernelvec（kernelvec.S中的保存/恢复序列）
    w_stvec((uint64)kernelvec);
}

// ============================================================
// 异常处理辅助函数
// ============================================================

/*
 * print_trap_info - 打印陷阱信息
 * 
 * 参数：tag - 描述性标签
 * 功能：打印scause、sepc、stval等关键CSR值，便于调试
 */
static void print_trap_info(const char *tag) {
    printf("%s: scause=%p sepc=%p stval=%p\n", 
           tag, (void*)r_scause(), (void*)r_sepc(), (void*)r_stval());
}

/*
 * handle_syscall - 系统调用处理
 * 
 * 当前实现：打印信息并panic（未实现完整系统调用）
 */
static void handle_syscall(void) {
    print_trap_info("syscall");
    printf("syscall handler not implemented\n");
    while(1);
}

/*
 * handle_instruction_page_fault - 指令页错误处理
 */
static void handle_instruction_page_fault(void) {
    print_trap_info("instruction page fault");
    printf("instruction page fault\n");
    while(1);
}

/*
 * handle_load_page_fault - 加载页错误处理
 */
static void handle_load_page_fault(void) {
    print_trap_info("load page fault");
    printf("load page fault\n");
    while(1);
}

/*
 * handle_store_page_fault - 存储页错误处理
 */
static void handle_store_page_fault(void) {
    print_trap_info("store page fault");
    printf("store page fault\n");
    while(1);
}

/*
 * handle_exception - 统一异常处理入口
 * 
 * 功能：根据scause分发到具体的异常处理函数
 * 
 * RISC-V异常码（scause）：
 * - 0: 指令地址未对齐
 * - 1: 指令访问错误
 * - 2: 非法指令
 * - 3: 断点
 * - 4: 加载地址未对齐
 * - 5: 加载访问错误
 * - 6: 存储地址未对齐
 * - 7: 存储访问错误
 * - 8: 用户模式ecall（系统调用）
 * - 9: S模式ecall
 * - 12: 指令页错误
 * - 13: 加载页错误
 * - 15: 存储页错误
 */
void handle_exception(void) {
    uint64 cause = r_scause();
    
    switch(cause) {
        case ECODE_SYSCALL:
            handle_syscall();
            break;
        case ECODE_INSTRUCTION_PAGE_FAULT:
            handle_instruction_page_fault();
            break;
        case ECODE_LOAD_PAGE_FAULT:
            handle_load_page_fault();
            break;
        case ECODE_STORE_PAGE_FAULT:
            handle_store_page_fault();
            break;
        case ECODE_ILLEGAL_INSTRUCTION:
            printf("handle_exception: illegal instruction sepc=%p stval=%p\n",
                   (void*)r_sepc(), (void*)r_stval());
            printf("illegal instruction\n");
            while(1);
            break;
        default:
            printf("handle_exception: unknown cause %p, sepc=%p, stval=%p\n",
                   (void*)cause, (void*)r_sepc(), (void*)r_stval());
            printf("Unknown exception\n");
            while(1);
    }
}

// ============================================================
// 时钟中断处理
// ============================================================

/*
 * clockintr - 时钟中断处理函数
 * 
 * 功能：递增系统时钟计数器ticks
 * 调用时机：每次时钟中断由devintr调用
 * 
 * 实现细节：
 * - 使用自旋锁保护ticks变量（多核环境下的竞争）
 * - 支持调试输出（通过ticks_print_limit控制）
 */
void clockintr(void) {
    acquire_tickslock();
    
#ifdef TICKER_DEBUG
    if (ticks_print_limit > 0 && ticks < (uint32_t)ticks_print_limit) {
        printf("%d tick from cpu %d\n", ++ticker, (int)r_tp());
    } else {
        ++ticker;
    }
#endif
    
    ticks++;
    
    release_tickslock();
}

// ============================================================
// 中断识别与分发
// ============================================================

/*
 * devintr - 设备中断识别与处理
 * 
 * 返回值：
 * - 2: 时钟中断
 * - 1: 其他设备中断（如UART）
 * - 0: 不是中断（是异常）
 * 
 * RISC-V scause寄存器格式：
 * - bit[63]: 1表示中断，0表示异常
 * - bit[62:0]: 中断/异常码
 * 
 * S模式中断码：
 * - 1: S软件中断（SSIP）
 * - 5: S定时器中断（STIP）
 * - 9: S外部中断（SEIP）
 */
int devintr(void) {
    uint64 scause = r_scause();
    
    // 检查是否为S模式外部中断（通过PLIC）
    // scause[63]=1表示异步中断，低8位=9表示S模式外部中断
    if ((scause & 0x8000000000000000L) && (scause & 0xff) == 9) {
        // S模式外部中断，通过PLIC获取中断号
        // 这里简化处理，不实现完整的PLIC claim/complete
        printf("[devintr] external interrupt via PLIC\n");
        return 1;
    }
    // 检查是否为S模式软件中断（由M模式定时器中断转发）
    else if (scause == 0x8000000000000001L) {
        // 软件中断：由timervec在M模式触发
        // 机制：M模式定时器中断 -> timervec设置sip.SSIP -> S模式软件中断
        
        // 只在CPU0处理时钟中断（避免多核重复计数）
        if (r_tp() == 0) {
            clockintr();
        }
        
        // 清除SSIP位以确认软件中断
        // SSIP是sip寄存器的bit[1]
        w_sip(r_sip() & ~2);
        
        return 2;
    }
    else {
        return 0;
    }
}

// ============================================================
// 内核陷阱处理主函数
// ============================================================

/*
 * kerneltrap - 内核陷阱处理主入口
 * 
 * 功能：处理在内核模式下发生的中断和异常
 * 调用者：kernelvec.S中的汇编代码
 * 
 * 处理流程：
 * 1. 保存当前状态（sepc, sstatus）
 * 2. 验证陷阱来自S模式
 * 3. 调用devintr识别中断类型
 * 4. 如果是异常则调用handle_exception
 * 5. 恢复sepc和sstatus
 * 
 * RISC-V状态保存：
 * - sepc: 陷阱发生时的PC
 * - sstatus: 陷阱发生时的状态
 * - 必须在处理完成后恢复，供sret指令使用
 */
void kerneltrap(void) {
    int which_dev = 0;
    uint64 sepc = r_sepc();
    uint64 sstatus = r_sstatus();
    
    // 验证陷阱来自S模式（SPP位应为1）
    if ((sstatus & SSTATUS_SPP) == 0) {
        printf("kerneltrap: not from supervisor mode\n");
        while(1);
    }
    
    // 验证中断已关闭（避免嵌套中断问题）
    if (intr_get() != 0) {
        printf("kerneltrap: interrupts enabled\n");
        while(1);
    }
    
    // 尝试处理中断
    which_dev = devintr();
    
    if (which_dev == 0) {
        // 不是中断，是异常
        printf("kerneltrap: unexpected trap scause=%p sepc=%p stval=%p\n",
               (void*)r_scause(), (void*)r_sepc(), (void*)r_stval());
        handle_exception();
    }
    
    // 恢复陷阱寄存器，供kernelvec.S的sret指令使用
    w_sepc(sepc);
    w_sstatus(sstatus);
}

// ============================================================
// 辅助函数（供测试使用）
// ============================================================

/*
 * get_ticks - 获取当前时钟计数
 */
uint32_t get_ticks(void) {
    uint32_t t;
    acquire_tickslock();
    t = ticks;
    release_tickslock();
    return t;
}

/*
 * set_ticks_print_limit - 设置tick打印限制
 */
void set_ticks_print_limit(int limit) {
    ticks_print_limit = limit;
}

