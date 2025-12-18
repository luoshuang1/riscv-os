#include "riscv.h"
#include "lib/print.h"
#include "lib/test_interrupt.h"
#include "mem/pmem.h"
#include "mem/vmem.h"
#include "proc/cpu.h"
#include "proc/proc.h"
#include "trap/trap.h"

volatile static int started = 0;

int main()
{
    int cpuid = r_tp();

    if(cpuid == 0) {
        // CPU 0: 主核心初始化
        print_init();

        printf("\n=== Lab4 test ===\n");
        printf("Initializing system...\n\n");

        // 初始化物理内存管理器
        pmem_init();
        printf("Physical memory initialized\n");
        
        // 初始化内核虚拟内存（页表）
        kvm_init();
        printf("Kernel virtual memory initialized\n");
        
        printf("About to initialize hart VM...\n");
        // 初始化当前 hart 的虚拟内存
        kvm_inithart();
        printf("Kernel VM enabled for hart %d\n", cpuid);
        
        // 初始化 CPU 结构
        cpu_init();
        printf("CPU structures initialized\n");
        
        // 初始化内核trap系统
        trap_kernel_init();
        trap_kernel_inithart();
        printf("Trap system initialized\n");
        
        // 开启中断（测试需要）
        intr_on();
        printf("Interrupts enabled\n");
        
        printf("\nSystem initialization complete.\n");
        
        // 运行中断功能测试
        printf("\n");
        printf("========================================\n");
        printf("  Starting Interrupt Functionality Tests\n");
        printf("========================================\n");
        
        test_run_all();
        
        // 测试完成后直接退出QEMU
        printf("\n");
        printf("========================================\n");
        printf("  Tests completed\n");
        printf("  Exiting QEMU...\n");
        printf("========================================\n");
        
        // 退出QEMU
        volatile uint32* exit_addr = (volatile uint32*)0x100000;
        *exit_addr = 0x5555;  // QEMU标准退出码
        
        // 如果退出失败，进入死循环
        while(1);

    } else {
        // 其他CPU核心初始化
        while(started == 0);
        __sync_synchronize();
        
        // 其他CPU核心初始化虚拟内存和trap
        kvm_inithart();
        trap_kernel_inithart();
        
        printf("CPU %d is ready!\n", cpuid);
    }

    // 其他CPU的主循环
    while (1) {
        // 空循环，等待调度
    }
}
