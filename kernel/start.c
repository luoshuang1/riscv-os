/*
 * start.c - 系统启动与M模式初始化
 * 
 * 功能概述：
 * 本文件负责系统启动时的关键初始化工作，包括：
 * 1. 配置从M模式到S模式的转换
 * 2. 设置中断委托机制（将中断/异常委托给S模式）
 * 3. 配置物理内存保护（PMP）
 * 4. 初始化定时器中断
 * 
 * RISC-V特权级概述：
 * - M模式（Machine）：最高特权级，固件运行的模式
 * - S模式（Supervisor）：操作系统内核运行的模式
 * - U模式（User）：用户程序运行的模式
 * 
 * 启动流程：
 * entry.S -> start() -> main()
 *           (M模式)    (S模式)
 */

#include "common.h"
#include "riscv.h"
#include "memlayout.h"

// ============================================================
// 全局变量与外部声明
// ============================================================

// 每个CPU的启动栈空间（entry.S使用）
// 16字节对齐，每个CPU分配4KB栈空间
__attribute__ ((aligned (16))) char stack0[4096 * NCPU];

// 每个CPU的定时器中断临时存储区域
// 每个CPU需要5个64位字的空间
uint64 timer_scratch[NCPU][5];

// 外部声明：定时器中断处理程序（kernelvec.S）
extern void timervec(void);

// 外部声明：主函数
extern void main(void);

// ============================================================
// 内部函数声明
// ============================================================
static void setup_supervisor_mode(void);
static void setup_interrupt_delegation(void);
static void setup_memory_protection(void);
static void timer_init(void);
static void setup_timer_scratch(int cpu_id, int timer_interval);

// ============================================================
// start - 系统启动入口（M模式）
// ============================================================
/*
 * 调用者：entry.S
 * 功能：完成M模式初始化，然后切换到S模式执行main()
 * 
 * 执行流程：
 * 1. 设置S模式相关配置
 * 2. 配置中断委托
 * 3. 配置内存保护
 * 4. 初始化定时器
 * 5. 执行mret切换到S模式
 */
void start(void)
{
    // 步骤1：设置管理者模式(Supervisor Mode)相关配置
    setup_supervisor_mode();
    
    // 步骤2：配置中断委托机制
    setup_interrupt_delegation();
    
    // 步骤3：配置物理内存保护
    setup_memory_protection();
    
    // 步骤4：初始化定时器中断
    timer_init();
    
    // 步骤5：保存当前CPU ID到tp寄存器
    // tp寄存器在S模式中用于标识当前CPU核心
    w_tp(r_mhartid());
    
    // 步骤6：执行mret切换到管理者模式并跳转到main()函数
    // mret会：
    // 1. 将PC设置为mepc的值（即main函数地址）
    // 2. 根据mstatus.MPP设置特权级为S模式
    // 3. 根据mstatus.MPIE设置中断使能状态
    asm volatile("mret");
}

// ============================================================
// setup_supervisor_mode - 配置S模式相关设置
// ============================================================
/*
 * 功能：准备从M模式切换到S模式
 * 
 * 配置内容：
 * 1. mstatus.MPP = S模式（mret后进入S模式）
 * 2. mepc = main函数地址（mret后跳转到main）
 * 3. satp = 0（禁用分页，后续由内核启用）
 * 
 * RISC-V mstatus寄存器格式：
 * - MPP[12:11]: 前一特权级（mret返回的目标特权级）
 *   - 00: U模式
 *   - 01: S模式
 *   - 11: M模式
 */
static void setup_supervisor_mode(void)
{
    // 读取当前mstatus值
    unsigned long mstatus = r_mstatus();
    
    // 清除MPP位域，准备设置新值
    mstatus &= ~MSTATUS_MPP_MASK;
    
    // 设置MPP为S模式（01）
    // 这样mret执行后会切换到S模式
    mstatus |= MSTATUS_MPP_S;
    
    // 写回mstatus
    w_mstatus(mstatus);
    
    // 设置mepc为main函数地址
    // mret会跳转到mepc指向的地址
    w_mepc((uint64)main);
    
    // 禁用分页机制
    // satp=0表示使用裸机地址（物理地址=虚拟地址）
    // 内核启动后会重新配置页表
    w_satp(0);
}

// ============================================================
// setup_interrupt_delegation - 配置中断委托机制
// ============================================================
/*
 * 功能：将中断和异常委托给S模式处理
 * 
 * RISC-V中断委托机制：
 * 默认情况下，所有中断和异常都由M模式处理。
 * 通过设置medeleg和mideleg，可以将特定的中断/异常委托给S模式。
 * 
 * medeleg（Machine Exception Delegation）：
 * - 每一位对应一种异常类型
 * - 位为1表示该异常委托给S模式
 * 
 * mideleg（Machine Interrupt Delegation）：
 * - 每一位对应一种中断类型
 * - 位为1表示该中断委托给S模式
 * 
 * 委托后的处理流程：
 * - 未委托：异常/中断 -> M模式处理
 * - 已委托：异常/中断 -> S模式处理（跳过M模式）
 */
static void setup_interrupt_delegation(void)
{
    // 将所有异常委托给S模式处理
    // 0xffff覆盖了常见的异常类型（0-15）
    w_medeleg(0xffff);
    
    // 将所有中断委托给S模式处理
    // 0xffff覆盖了S模式的中断类型
    w_mideleg(0xffff);
    
    // 启用S模式的中断
    // SIE_SEIE: S模式外部中断使能（PLIC）
    // SIE_STIE: S模式定时器中断使能
    // SIE_SSIE: S模式软件中断使能
    w_sie(r_sie() | SIE_SEIE | SIE_STIE | SIE_SSIE);
}

// ============================================================
// setup_memory_protection - 配置物理内存保护(PMP)
// ============================================================
/*
 * 功能：配置PMP以允许S模式访问所有物理内存
 * 
 * RISC-V PMP机制：
 * PMP（Physical Memory Protection）允许M模式限制低特权级对物理内存的访问。
 * 包括：
 * - pmpaddr0-15: 地址寄存器，定义保护区域
 * - pmpcfg0-3: 配置寄存器，定义访问权限
 * 
 * pmpcfg格式（每个条目8位）：
 * - L: 锁定位（防止修改）
 * - A[4:3]: 地址匹配模式（NAPOT=11）
 * - X: 执行权限
 * - W: 写权限
 * - R: 读权限
 * 
 * 这里的配置：
 * - 使用最大地址范围（覆盖所有物理内存）
 * - 授予读、写、执行权限
 */
static void setup_memory_protection(void)
{
    // 设置PMP地址范围为最大值
    // 0x3fffffffffffff 使用NAPOT模式覆盖整个地址空间
    w_pmpaddr0(0x3fffffffffffffull);
    
    // 设置PMP配置
    // 0xf = 1111二进制 = NAPOT模式 + 读 + 写 + 执行权限
    w_pmpcfg0(0xf);
}

// ============================================================
// timer_init - 初始化定时器中断
// ============================================================
/*
 * 功能：配置M模式定时器中断
 * 
 * RISC-V定时器机制：
 * - mtime: 单调递增的时间计数器（全局共享）
 * - mtimecmp: 每个hart独立的比较寄存器
 * - 当mtime >= mtimecmp时，触发M模式定时器中断
 * 
 * 中断转发策略：
 * M模式定时器中断不直接处理时钟逻辑，而是：
 * 1. timervec更新mtimecmp（设置下次中断）
 * 2. timervec设置sip.SSIP（触发S模式软件中断）
 * 3. S模式内核处理时钟事件
 * 
 * 这种设计的优点：
 * - M模式处理尽可能简单快速
 * - 时钟逻辑在S模式实现，便于内核控制
 * - 避免在M模式持有复杂状态
 */
static void timer_init(void)
{
    int cpu_id = r_mhartid();
    int timer_interval = 1000000;  // 定时器间隔（CPU周期数）
    
    // 设置第一次定时器中断的时间
    // CLINT_MTIMECMP返回该hart的mtimecmp寄存器地址
    // CLINT_MTIME返回全局mtime寄存器地址
    *(uint64*)CLINT_MTIMECMP(cpu_id) = *(uint64*)CLINT_MTIME + timer_interval;
    
    // 为timervec准备scratch内存区域
    setup_timer_scratch(cpu_id, timer_interval);
    
    // 设置M模式的陷阱处理程序为timervec
    w_mtvec((uint64)timervec);
    
    // 启用M模式中断（mstatus.MIE）
    w_mstatus(r_mstatus() | MSTATUS_MIE);
    
    // 启用M模式定时器中断（mie.MTIE）
    w_mie(r_mie() | MIE_MTIE);
}

// ============================================================
// setup_timer_scratch - 设置定时器scratch区域
// ============================================================
/*
 * 功能：初始化timervec使用的临时存储区域
 * 
 * mscratch寄存器：
 * M模式专用的临时存储寄存器，通常用于保存指针。
 * 在中断处理中，用于保存上下文时的临时存储。
 * 
 * scratch数组布局：
 * [0-7]:   保存a1的空间
 * [8-15]:  保存a2的空间
 * [16-23]: 保存a3的空间
 * [24-31]: CLINT_MTIMECMP地址
 * [32-39]: 定时器中断间隔
 * 
 * timervec使用流程：
 * 1. 交换a0和mscratch（a0现在指向scratch数组）
 * 2. 保存a1/a2/a3到scratch[0-2]
 * 3. 从scratch[3]读取mtimecmp地址
 * 4. 从scratch[4]读取间隔
 * 5. 更新mtimecmp
 * 6. 设置sip.SSIP
 * 7. 恢复寄存器并返回
 */
static void setup_timer_scratch(int cpu_id, int timer_interval)
{
    // 获取该CPU的scratch数组指针
    uint64 *scratch = &timer_scratch[cpu_id][0];
    
    // 设置mtimecmp寄存器地址（供timervec使用）
    scratch[3] = CLINT_MTIMECMP(cpu_id);
    
    // 设置定时器中断间隔（供timervec使用）
    scratch[4] = timer_interval;
    
    // 将scratch数组地址存储到mscratch寄存器
    w_mscratch((uint64)scratch);
}

