/* kernel/vm.c
 * 内核虚拟内存初始化
 * 参考 xv6 的 vm.c
 */

#include "vmm.h"
#include "pmm.h"
#include "riscv.h"

/* printf函数声明 */
extern void printf(const char *fmt, ...);

extern char _etext[];
extern char _end[];

/*
 * 初始化内核页表
 * 
 * 映射内容：
 * 1. 内核代码段（KERNBASE到etext）：R+X权限
 * 2. 内核数据段（etext到PHYSTOP）：R+W权限
 * 3. UART设备（UART0）：R+W权限
 * 
 * 采用恒等映射（虚拟地址=物理地址），简化实现
 */
void kvminit(void)
{
    uint64 etext_addr = (uint64)_etext;
    
    printf("kvminit: creating kernel page table\n");
    
    /* 创建内核页表 */
    kernel_pagetable = create_pagetable();
    if (kernel_pagetable == 0) {
        printf("kvminit: failed to create page table\n");
        return;
    }
    
    /* 映射内核代码段：KERNBASE 到 etext，R+X权限 */
    if (map_region(kernel_pagetable, KERNBASE, KERNBASE, 
                   etext_addr - KERNBASE, PTE_R | PTE_X) < 0) {
        printf("kvminit: failed to map kernel code\n");
        return;
    }
    printf("kvminit: mapped kernel code [0x%x, 0x%x)\n", (uint32)KERNBASE, (uint32)etext_addr);
    
    /* 映射内核数据段：etext 到 _end，R+W权限（只映射实际使用的部分） */
    extern char _end[];
    uint64 end_addr = (uint64)_end;
    if (map_region(kernel_pagetable, etext_addr, etext_addr,
                   PGROUNDUP(end_addr) - etext_addr, PTE_R | PTE_W) < 0) {
        printf("kvminit: failed to map kernel data\n");
        return;
    }
    printf("kvminit: mapped kernel data [0x%x, 0x%x)\n", (uint32)etext_addr, (uint32)PGROUNDUP(end_addr));
    
    /* 映射UART设备 */
    if (map_region(kernel_pagetable, UART0, UART0, UART0_SIZE, PTE_R | PTE_W) < 0) {
        printf("kvminit: failed to map UART\n");
        return;
    }
    printf("kvminit: mapped UART [0x%x, 0x%x)\n", (uint32)UART0, (uint32)(UART0 + UART0_SIZE));
    
    printf("kvminit: kernel page table created successfully\n");
}

/*
 * 激活内核页表
 * 
 * 1. 设置SATP寄存器
 * 2. 执行sfence.vma刷新TLB
 */
void kvminithart(void)
{
    if (kernel_pagetable == 0) {
        printf("kvminithart: kernel page table not initialized\n");
        return;
    }
    
    printf("kvminithart: activating kernel page table\n");
    
    /* 设置SATP寄存器 */
    w_satp(MAKE_SATP(kernel_pagetable));
    
    /* 刷新TLB */
    sfence_vma();
    
    printf("kvminithart: virtual memory enabled\n");
}

