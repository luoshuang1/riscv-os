// 中断功能测试模块
#include "lib/print.h"
#include "lib/lock.h"
#include "lib/test_interrupt.h"
#include "dev/timer.h"
#include "dev/uart.h"
#include "riscv.h"

// 测试用的中断计数器（带锁保护）
static struct {
    spinlock_t lock;
    volatile int timer_interrupt_count;
    volatile int test_active;
    volatile int exception_test_mode;
    volatile exception_test_result_t exception_result;
    volatile int exit_requested;  // 退出请求标志
} test_state;

// 初始化测试状态
void test_interrupt_init(void)
{
    spinlock_init(&test_state.lock, "test_interrupt");
    test_state.timer_interrupt_count = 0;
    test_state.test_active = 0;
    test_state.exception_test_mode = 0;
    test_state.exception_result.exception_occurred = 0;
    test_state.exit_requested = 0;
}

// 检查是否请求退出
int test_is_exit_requested(void)
{
    int requested;
    spinlock_acquire(&test_state.lock);
    requested = test_state.exit_requested;
    spinlock_release(&test_state.lock);
    return requested;
}

// 设置异常测试模式
void test_set_exception_test_mode(int enabled)
{
    spinlock_acquire(&test_state.lock);
    test_state.exception_test_mode = enabled;
    test_state.exception_result.exception_occurred = 0;
    spinlock_release(&test_state.lock);
}

// 获取异常测试模式
int test_is_exception_test_mode(void)
{
    int mode;
    spinlock_acquire(&test_state.lock);
    mode = test_state.exception_test_mode;
    spinlock_release(&test_state.lock);
    return mode;
}

// 设置异常测试结果
void test_set_exception_result(exception_test_result_t* result)
{
    spinlock_acquire(&test_state.lock);
    test_state.exception_result = *result;
    spinlock_release(&test_state.lock);
}

// 获取异常测试结果
int test_get_exception_result(exception_test_result_t* result)
{
    int occurred;
    spinlock_acquire(&test_state.lock);
    *result = test_state.exception_result;
    occurred = test_state.exception_result.exception_occurred;
    spinlock_release(&test_state.lock);
    return occurred;
}

// 获取时间（使用机器周期计数器）
uint64 get_time(void)
{
    return r_time();
}

// 等待用户按下空格键或退出键
// 返回: 0=继续, 1=退出
int wait_for_space_key(void)
{
    printf("\nPress SPACE to continue, or 'Q' to quit testing...\n");
    
    int c;
    while (1) {
        c = uart_getc_sync();
        if (c == ' ') {  // 空格键继续
            printf("\n");
            return 0;
        } else if (c == 'q' || c == 'Q') {  // Q键退出
            printf("\n");
            spinlock_acquire(&test_state.lock);
            test_state.exit_requested = 1;
            spinlock_release(&test_state.lock);
            return 1;
        } else if (c != -1) {
            // 如果输入了其他字符，忽略
        }
        // 如果 c == -1，说明没有输入，继续等待
    }
}

// 获取时钟中断计数（线程安全）
int test_get_interrupt_count(void)
{
    int count;
    spinlock_acquire(&test_state.lock);
    count = test_state.timer_interrupt_count;
    spinlock_release(&test_state.lock);
    return count;
}

// 增加中断计数（由中断处理函数调用）
void test_increment_interrupt_count(void)
{
    spinlock_acquire(&test_state.lock);
    test_state.timer_interrupt_count++;
    spinlock_release(&test_state.lock);
}

// 重置中断计数
void test_reset_interrupt_count(void)
{
    spinlock_acquire(&test_state.lock);
    test_state.timer_interrupt_count = 0;
    spinlock_release(&test_state.lock);
}

// 设置测试激活状态
void test_set_active(int active)
{
    spinlock_acquire(&test_state.lock);
    test_state.test_active = active;
    spinlock_release(&test_state.lock);
}

// 获取测试激活状态
int test_is_active(void)
{
    int active;
    spinlock_acquire(&test_state.lock);
    active = test_state.test_active;
    spinlock_release(&test_state.lock);
    return active;
}

// 时钟中断测试
void test_timer_interrupt(void)
{
    printf("\n=== Timer Interrupt Test ===\n");
    
    // 重置计数器
    test_reset_interrupt_count();
    test_set_active(1);
    
    // 记录中断前的时间
    uint64 start_time = get_time();
    uint64 start_ticks = timer_get_ticks();
    
    printf("Starting timer interrupt test...\n");
    printf("  Start time: %lu cycles\n", start_time);
    printf("  Start ticks: %lu\n", start_ticks);
    printf("  Waiting for 5 interrupts...\n");
    
    // 确保中断已开启
    intr_on();
    
    int last_count = 0;
    int interrupt_count = 0;
    
    // 等待几次中断
    while (interrupt_count < 5) {
        interrupt_count = test_get_interrupt_count();
        
        // 如果计数增加，输出信息
        if (interrupt_count > last_count) {
            uint64 current_time = get_time();
            uint64 current_ticks = timer_get_ticks();
            printf("  Interrupt #%d detected! (time: %lu, ticks: %lu)\n", 
                   interrupt_count, current_time, current_ticks);
            last_count = interrupt_count;
        }
        
        // 简单延时，避免忙等待
        for (volatile int i = 0; i < 100000; i++);
    }
    
    test_set_active(0);
    
    uint64 end_time = get_time();
    uint64 end_ticks = timer_get_ticks();
    uint64 elapsed_cycles = end_time - start_time;
    uint64 elapsed_ticks = end_ticks - start_ticks;
    
    printf("\nTimer test completed:\n");
    printf("  Total interrupts: %d\n", interrupt_count);
    printf("  Elapsed cycles: %lu\n", elapsed_cycles);
    printf("  Elapsed ticks: %lu\n", elapsed_ticks);
    printf("  Average cycles per interrupt: %lu\n", 
           elapsed_cycles / (interrupt_count > 0 ? interrupt_count : 1));
    printf("=== Timer Interrupt Test Passed ===\n");
    if (wait_for_space_key()) {
        return;  // 用户请求退出
    }
}

// 异常处理测试
void test_exception_handling(void)
{
    printf("\n=== Exception Handling Test ===\n");
    
    // 测试1: 验证异常处理机制存在
    printf("Test 1: Exception handler verification\n");
    uint64 stvec = r_stvec();
    printf("  stvec (trap vector) = 0x%lx\n", stvec);
    if (stvec != 0) {
        printf("  ✓ Exception handler is set\n");
    } else {
        printf("  ✗ Exception handler is not set!\n");
    }
    
    // 测试2: 检查中断使能状态
    printf("\nTest 2: Interrupt enable status\n");
    int sie = r_sie();
    int sstatus = r_sstatus();
    printf("  SIE register = 0x%lx\n", sie);
    printf("  SSTATUS register = 0x%lx\n", sstatus);
    printf("  SIE bit (S-mode interrupt enable) = %d\n", 
           (sstatus & SSTATUS_SIE) ? 1 : 0);
    printf("  STIE bit (timer interrupt enable) = %d\n",
           (sie & SIE_STIE) ? 1 : 0);
    
    // 测试3: 非法指令异常
    printf("\nTest 4: Illegal instruction exception\n");
    test_set_exception_test_mode(1);
    exception_test_result_t result;
    result.exception_occurred = 0;
    
    printf("  Executing illegal instruction (0x00000000)...\n");
    
    // 使用内联汇编执行非法指令
    // 0x00000000 在 RISC-V 中是一个保留的非法指令编码
    asm volatile (
        ".word 0x00000000\n"  // 非法指令
        "nop\n"               // 如果异常被正确处理，会跳到这里
    );
    
    // 检查异常是否被捕获
    if (test_get_exception_result(&result)) {
        printf("  ✓ Exception caught successfully!\n");
        printf("    Exception type: %s\n", result.exception_name);
        printf("    sepc = 0x%lx\n", result.sepc);
        printf("    stval = 0x%lx\n", result.stval);
        printf("    scause = 0x%lx\n", result.scause);
        
        if ((result.scause & 0xf) == 2) {
            printf("  ✓ Correctly identified as Illegal instruction exception\n");
        } else {
            printf("  ✗ Unexpected exception type\n");
        }
    } else {
        printf("  ✗ Exception was not caught!\n");
    }
    
    // 测试5: 内存访问异常（访问无效地址）
    printf("\nTest 5: Memory access exception\n");
    // 重置异常结果状态
    test_set_exception_test_mode(0);
    test_set_exception_test_mode(1);
    result.exception_occurred = 0;
    
    printf("  Attempting to access invalid memory address (0x0)...\n");
    
    // 尝试访问地址0（通常是无效的）
    // 注意：在启用虚拟内存的情况下，地址0可能触发页错误而不是访问错误
    volatile uint64 value = 0;
    
    // 尝试读取无效地址
    // 使用内联汇编，确保异常能被正确捕获
    // 使用标签来标记异常发生的位置
    asm volatile (
        "1:\n"
        "li t0, 0x0\n"
        "ld %0, 0(t0)\n"
        "2:\n"
        "nop\n"
        : "=r" (value)
        :
        : "t0", "memory"
    );
    
    // 等待异常处理完成
    // 给异常处理足够的时间
    for (volatile int i = 0; i < 50000; i++);
    
    // 检查异常是否被捕获
    if (test_get_exception_result(&result)) {
        printf("  ✓ Exception caught successfully!\n");
        printf("    Exception type: %s\n", result.exception_name);
        printf("    sepc = 0x%lx\n", result.sepc);
        printf("    stval = 0x%lx (fault address)\n", result.stval);
        printf("    scause = 0x%lx\n", result.scause);
        
        uint64 cause = result.scause & 0xf;
        if (cause == 5 || cause == 13) {  // Load access fault or Load page fault
            printf("  ✓ Correctly identified as memory access exception\n");
        } else {
            printf("  ⚠ Unexpected exception type (cause=%lu), but exception was caught\n", cause);
        }
    } else {
        printf("  ⚠ Exception was not caught\n");
        printf("    Note: Address 0x0 may be mapped or handled differently\n");
        printf("    This is not necessarily an error - continuing...\n");
    }
    
    // 测试6: 对齐异常（访问未对齐的地址）
    printf("\nTest 6: Address misalignment exception\n");
    result.exception_occurred = 0;
    printf("  Attempting to access misaligned address (0x80000001)...\n");
    
    // 尝试访问未对齐的地址（64位对齐要求地址是8的倍数）
    volatile uint64 misaligned_value;
    
    asm volatile (
        "li t0, 0x80000001\n"
        "ld %0, 0(t0)\n"
        "nop\n"
        : "=r" (misaligned_value)
        :
        : "t0"
    );
    
    // 检查异常是否被捕获
    if (test_get_exception_result(&result)) {
        printf("  ✓ Exception caught successfully!\n");
        printf("    Exception type: %s\n", result.exception_name);
        printf("    sepc = 0x%lx\n", result.sepc);
        printf("    stval = 0x%lx (misaligned address)\n", result.stval);
        
        uint64 cause = result.scause & 0xf;
        if (cause == 4) {  // Load address misaligned
            printf("  ✓ Correctly identified as address misalignment exception\n");
        } else {
            printf("  ⚠ Unexpected exception type (cause=%lu)\n", cause);
        }
    } else {
        printf("  ⚠ Exception was not caught (may be handled by hardware)\n");
    }
    
    test_set_exception_test_mode(0);
    
    printf("\n=== Exception Handling Test Completed ===\n");
    if (wait_for_space_key()) {
        return;  // 用户请求退出
    }
}

// 中断开销测试
void test_interrupt_overhead(void)
{
    printf("\n=== Interrupt Overhead Test ===\n");
    
    // 测试1: 测量中断处理时间
    printf("Test 1: Measuring interrupt handler overhead\n");
    
    test_reset_interrupt_count();
    test_set_active(1);
    
    uint64 start_time = get_time();
    uint64 start_ticks = timer_get_ticks();
    
    // 等待10次中断
    int target = 10;
    while (test_get_interrupt_count() < target) {
        for (volatile int i = 0; i < 100000; i++);
    }
    
    uint64 end_time = get_time();
    uint64 end_ticks = timer_get_ticks();
    
    uint64 total_cycles = end_time - start_time;
    uint64 total_ticks = end_ticks - start_ticks;
    uint64 avg_cycles_per_interrupt = total_cycles / target;
    
    printf("  Processed %d interrupts\n", target);
    printf("  Total cycles: %lu\n", total_cycles);
    printf("  Total ticks: %lu\n", total_ticks);
    printf("  Average cycles per interrupt: %lu\n", avg_cycles_per_interrupt);
    
    // 测试2: 中断频率对性能的影响
    printf("\nTest 2: Interrupt frequency impact\n");
    printf("  Current INTERVAL setting: %d cycles\n", INTERVAL);
    printf("  Estimated interrupt frequency: ~%.2f Hz\n", 
           1000000000.0 / INTERVAL);  // 假设1GHz CPU
    
    test_set_active(0);
    
    printf("\n=== Interrupt Overhead Test Completed ===\n");
    if (wait_for_space_key()) {
        return;  // 用户请求退出
    }
}

// 调试信息输出
void test_debug_interrupt_registers(void)
{
    printf("\n=== Interrupt Register Debug Info ===\n");
    
    // 基础设置验证
    printf("1. Basic Register Settings:\n");
    
    uint64 stvec = r_stvec();
    printf("   stvec (trap vector) = 0x%lx", stvec);
    if (stvec != 0 && (stvec & 0x3) == 0) {
        printf(" ✓ (aligned)\n");
    } else {
        printf(" ✗ (not aligned or zero)\n");
    }
    
    uint64 sie = r_sie();
    printf("   sie (interrupt enable) = 0x%lx\n", sie);
    printf("     STIE (timer) = %d\n", (sie & SIE_STIE) ? 1 : 0);
    printf("     SSIE (software) = %d\n", (sie & SIE_SSIE) ? 1 : 0);
    printf("     SEIE (external) = %d\n", (sie & SIE_SEIE) ? 1 : 0);
    
    uint64 sstatus = r_sstatus();
    printf("   sstatus = 0x%lx\n", sstatus);
    printf("     SIE (global interrupt enable) = %d\n", 
           (sstatus & SSTATUS_SIE) ? 1 : 0);
    printf("     SPP (previous mode) = %d\n", 
           (sstatus & SSTATUS_SPP) ? 1 : 0);
    
    uint64 sip = r_sip();
    printf("   sip (interrupt pending) = 0x%lx\n", sip);
    
    // 中断向量地址验证
    printf("\n2. Interrupt Vector Address Verification:\n");
    if (stvec != 0) {
        printf("   ✓ Trap vector is set to 0x%lx\n", stvec);
        printf("   ✓ Address alignment: %s\n", 
               (stvec & 0x3) == 0 ? "OK" : "FAIL");
    } else {
        printf("   ✗ Trap vector is not set!\n");
    }
    
    // 中断使能位验证
    printf("\n3. Interrupt Enable Bits:\n");
    int global_enabled = (sstatus & SSTATUS_SIE) != 0;
    int timer_enabled = (sie & SIE_STIE) != 0;
    
    printf("   Global interrupt enable (SIE): %s\n", 
           global_enabled ? "✓ ENABLED" : "✗ DISABLED");
    printf("   Timer interrupt enable (STIE): %s\n",
           timer_enabled ? "✓ ENABLED" : "✗ DISABLED");
    
    if (global_enabled && timer_enabled) {
        printf("   ✓ Interrupts are properly enabled\n");
    } else {
        printf("   ✗ Interrupts are not fully enabled!\n");
    }
    
    // 当前状态
    printf("\n4. Current State:\n");
    printf("   CPU ID: %lu\n", r_tp());
    printf("   Timer ticks: %lu\n", timer_get_ticks());
    printf("   Interrupt count: %d\n", test_get_interrupt_count());
    
    printf("\n=== Debug Info Completed ===\n");
    if (wait_for_space_key()) {
        return;  // 用户请求退出
    }
}


// 运行所有测试
// 返回: 0=正常完成, 1=用户请求退出
int test_run_all(void)
{
    printf("\n");
    printf("========================================\n");
    printf("  INTERRUPT FUNCTIONALITY TEST SUITE\n");
    printf("========================================\n");
    
    // 初始化测试模块
    test_interrupt_init();
    
    // 输出调试信息
    test_debug_interrupt_registers();
    
    // 检查是否请求退出
    if (test_is_exit_requested()) {
        return 1;
    }
    
    // 运行各项测试
    test_timer_interrupt();
    if (test_is_exit_requested()) {
        return 1;
    }
    
    test_exception_handling();
    if (test_is_exit_requested()) {
        return 1;
    }
    
    test_interrupt_overhead();
    if (test_is_exit_requested()) {
        return 1;
    }
    
    printf("========================================\n");
    printf("  ALL TESTS COMPLETED\n");
    printf("========================================\n\n");
    
    return 0;
}

