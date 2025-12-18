/* kernel/main.c
 * C 主函数 - 交互式键盘测试
 * 
 * 功能：
 * 通过键盘输入测试光标定位、清除行、清屏、颜色输出
 * 
 * 按键说明：
 * '1' - 测试光标定位
 * '2' - 测试清除行
 * '3' - 测试清屏
 * '4' - 测试颜色输出（红色）
 * '5' - 测试颜色输出（绿色）
 * '6' - 测试颜色输出（蓝色）
 * 'h' - 显示帮助信息
 * 'q' - 退出程序
 */

/* 外部符号，由链接脚本定义 */
extern char _bss_start[];
extern char _bss_end[];
extern char _etext[];
extern char _edata[];
extern char _end[];

/* 包含头文件 */
#include "vmm.h"
#include "pmm.h"
#include "riscv.h"

/* 函数声明 */
void printf(const char *fmt, ...);
void clear_screen(void);
void console_goto_xy(int row, int col);
void console_clear_line(void);
void console_cursor_up(int n);
void console_cursor_home(void);
void printf_color(int color, const char *fmt, ...);
char console_getc(void);

/* 颜色定义 */
#define COLOR_BLACK   0
#define COLOR_RED     1
#define COLOR_GREEN   2
#define COLOR_YELLOW  3
#define COLOR_BLUE    4
#define COLOR_MAGENTA 5
#define COLOR_CYAN    6
#define COLOR_WHITE   7

/* 显示帮助信息 */
void show_help(void)
{
    printf("\n=== Keyboard Test Menu ===\n");
    printf("Press a key to test:\n");
    printf("  '1' - Test cursor positioning\n");
    printf("  '2' - Test clear line\n");
    printf("  '3' - Test clear screen\n");
    printf("  '4' - Test color output (RED)\n");
    printf("  '5' - Test color output (GREEN)\n");
    printf("  '6' - Test color output (BLUE)\n");
    printf("  '7' - Test printf formats (%%d, %%x, %%s, %%c, %%%%)\n");
    printf("  '8' - Show memory statistics\n");
    printf("  '9' - Dump kernel page table\n");
    printf("  'a' - Test physical memory allocator\n");
    printf("  'b' - Test pagetable functions\n");
    printf("  'c' - Test virtual memory activation\n");
    printf("  'h' - Show this help\n");
    printf("  'q' - Quit\n");
    printf("==========================\n");
}

/* 测试1：光标定位 */
void test_cursor_positioning(void)
{
    char key;
    
    printf("\n[Test 1] Cursor Positioning\n");
    printf("Outputting text at different positions...\n");
    
    /* 先输出一些内容 */
    printf("Line 1: Normal text\n");
    printf("Line 2: Normal text\n");
    printf("Line 3: Normal text\n");
    
    /* 提示用户按空格继续 */
    printf("(Press SPACE to continue after cursor moves to Line 1...)\n");
    
    /* 使用相对移动：向上移动4行，回到 "Line 1" 那一行 */
    /* 当前光标在提示信息之后，向上4行到达 "Line 1" */
    console_cursor_up(4);
    console_cursor_home();  /* 移动到行首 */
    printf("<- At Line 1");
    
    /* 等待用户按空格键 */
    while (1) {
        key = console_getc();
        if (key == ' ') {
            break;  /* 按空格键，继续执行 */
        }
        /* 忽略其他按键，不输出 */
    }
    
    printf("\nContinuing...\n");
    
    /* 移动到 "Line 2" 那一行 */
    console_cursor_up(2);  /* 从当前位置向上2行到达 "Line 2" */
    console_cursor_home();
    printf("<- At Line 2\n");  /* 添加换行，确保光标移动到下一行 */
    
    /* 确保光标回到正常位置（最后一行） */
    printf("Back to normal position\n");
    printf("Test completed!\n");
    /* 输出多个换行符，确保光标移动到屏幕底部 */
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

/* 测试2：清除行 */
void test_clear_line(void)
{
    char key;
    
    printf("\n[Test 2] Clear Line\n");
    printf("Line 1: This will be cleared\n");
    printf("Line 2: This will stay\n");
    printf("Line 3: This will stay\n");
    
    /* 提示用户按空格继续 */
    printf("(Press SPACE to clear Line 1 after cursor moves...)\n");
    
    /* 使用相对移动：向上移动4行，回到 "Line 1" 那一行 */
    /* 当前光标在提示信息之后，向上4行到达 "Line 1" */
    console_cursor_up(4);
    console_cursor_home();  /* 移动到行首 */
    
    /* 等待用户按空格键 */
    while (1) {
        key = console_getc();
        if (key == ' ') {
            break;  /* 按空格键，继续执行 */
        }
        /* 忽略其他按键，不输出 */
    }
    
    /* 清除当前行 */
    console_clear_line();
    printf("Line 1: CLEARED AND REWRITTEN!\n");
    
    /* 确保光标回到正常位置（最后一行） */
    printf("Test completed!\n");
    /* 输出多个换行符，确保光标移动到屏幕底部 */
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

/* 测试3：清屏 */
void test_clear_screen(void)
{
    printf("\n[Test 3] Clear Screen\n");
    printf("Filling screen with lines...\n");
    
    for (int i = 1; i <= 10; i++) {
        printf("Line %d: Filling screen content\n", i);
    }
    
    printf("\nScreen will be cleared in 1 second...\n");
    
    /* 简单延时 */
    for (volatile int i = 0; i < 500000; i++);
    
    clear_screen();
    printf("Screen cleared! This is the only line now.\n");
    printf("Test completed!\n");
    /* 输出多个换行符，确保光标移动到屏幕底部 */
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

/* 测试4：颜色输出 - 红色 */
void test_color_red(void)
{
    printf("\n[Test 4] Color Output - RED\n");
    printf_color(COLOR_RED, "This is RED text\n");
    printf_color(COLOR_RED, "Error: %d errors found!\n", 42);
    printf_color(COLOR_RED, "Critical: System %s\n", "FAILED");
    printf("Back to normal color\n");
    printf("Test completed!\n");
    /* 输出多个换行符，确保光标移动到屏幕底部 */
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

/* 测试5：颜色输出 - 绿色 */
void test_color_green(void)
{
    printf("\n[Test 5] Color Output - GREEN\n");
    printf_color(COLOR_GREEN, "This is GREEN text\n");
    printf_color(COLOR_GREEN, "Success: %s completed!\n", "Task");
    printf_color(COLOR_GREEN, "Status: %d%% done\n", 100);
    printf("Back to normal color\n");
    printf("Test completed!\n");
    /* 输出多个换行符，确保光标移动到屏幕底部 */
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

/* 测试6：颜色输出 - 蓝色 */
void test_color_blue(void)
{
    printf("\n[Test 6] Color Output - BLUE\n");
    printf_color(COLOR_BLUE, "This is BLUE text\n");
    printf_color(COLOR_BLUE, "Info: Address 0x%x\n", 0x12345678);
    printf_color(COLOR_BLUE, "Debug: Value is %d\n", 12345);
    printf("Back to normal color\n");
    printf("Test completed!\n");
    /* 输出多个换行符，确保光标移动到屏幕底部 */
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

/* 测试7：printf格式测试 */
void test_printf_formats(void)
{
    printf("\n[Test 7] Printf Format Testing\n");
    printf("Testing all printf format specifiers:\n");
    printf("=====================================\n");
    
    /* 测试 %d - 十进制整数 */
    printf("1. %%d (decimal):\n");
    printf("   Positive: %d\n", 12345);
    printf("   Negative: %d\n", -12345);
    printf("   Zero: %d\n", 0);
    printf("   INT_MAX: %d\n", 2147483647);
    printf("   INT_MIN: %d\n", -2147483648);
    
    /* 测试 %x - 十六进制整数 */
    printf("\n2. %%x (hexadecimal):\n");
    printf("   Small: 0x%x\n", 0x123);
    printf("   Large: 0x%x\n", 0x12345678);
    printf("   Zero: 0x%x\n", 0x0);
    printf("   Max: 0x%x\n", 0xFFFFFFFF);
    
    /* 测试 %s - 字符串 */
    printf("\n3. %%s (string):\n");
    printf("   Normal: %s\n", "Hello World");
    printf("   Empty: '%s'\n", "");
    printf("   Number: %s\n", "12345");
    
    /* 测试 %c - 字符 */
    printf("\n4. %%c (character):\n");
    printf("   Letter: %c\n", 'A');
    printf("   Digit: %c\n", '5');
    printf("   Symbol: %c\n", '@');
    printf("   Space: '%c'\n", ' ');
    
    /* 测试 %% - 百分号 */
    printf("\n5. %%%% (percent sign):\n");
    printf("   Single: %%\n");
    printf("   Multiple: %%%%\n");
    printf("   With text: Progress: 50%%\n");
    
    /* 测试组合格式 */
    printf("\n6. Combined formats:\n");
    printf("   Name: %s, Age: %d, Score: 0x%x\n", "Alice", 25, 0xABCD);
    printf("   Char: %c, String: %s, Number: %d\n", 'X', "test", 42);
    
    printf("\nTest completed!\n");
    /* 输出多个换行符，确保光标移动到屏幕底部 */
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

/* 测试1：物理内存分配器测试 */
void test_physical_memory(void)
{
    void *page1, *page2, *page3;
    uint64 addr1, addr2;
    
    printf("\n[Test A] Physical Memory Allocator\n");
    printf("=====================================\n");
    
    /* 显示初始状态 */
    printf("Initial state:\n");
    pmm_stats();
    
    /* 测试基本分配 */
    printf("\n1. Testing basic allocation...\n");
    page1 = alloc_page();
    page2 = alloc_page();
    
    if (page1 == 0 || page2 == 0) {
        printf("ERROR: alloc_page() returned NULL!\n");
        return;
    }
    
    printf("   Allocated page1 at: 0x%x\n", (uint32)(uint64)page1);
    printf("   Allocated page2 at: 0x%x\n", (uint32)(uint64)page2);
    
    /* 检查页对齐 */
    addr1 = (uint64)page1;
    addr2 = (uint64)page2;
    if ((addr1 & 0xFFF) != 0) {
        printf("ERROR: page1 not page-aligned! (0x%x)\n", (uint32)addr1);
    } else {
        printf("   ✓ page1 is page-aligned\n");
    }
    if ((addr2 & 0xFFF) != 0) {
        printf("ERROR: page2 not page-aligned! (0x%x)\n", (uint32)addr2);
    } else {
        printf("   ✓ page2 is page-aligned\n");
    }
    
    /* 检查页面不同 */
    if (page1 == page2) {
        printf("ERROR: page1 and page2 are the same!\n");
    } else {
        printf("   ✓ page1 and page2 are different\n");
    }
    
    /* 测试数据写入和读取 */
    printf("\n2. Testing data write/read...\n");
    *(int*)page1 = 0x12345678;
    if (*(int*)page1 == 0x12345678) {
        printf("   ✓ Data write/read successful\n");
    } else {
        printf("   ERROR: Data mismatch! Expected 0x12345678, got 0x%x\n", *(int*)page1);
    }
    
    /* 测试释放和重新分配 */
    printf("\n3. Testing free and reallocation...\n");
    free_page(page1);
    printf("   Freed page1\n");
    
    page3 = alloc_page();
    if (page3 == 0) {
        printf("   ERROR: Failed to allocate page3 after freeing page1!\n");
    } else {
        printf("   Allocated page3 at: 0x%x\n", (uint32)(uint64)page3);
        if (page3 == page1) {
            printf("   ✓ page3 reused page1's address (expected behavior)\n");
        } else {
            printf("   Note: page3 is at different address (may be from different pool)\n");
        }
    }
    
    /* 清理 */
    free_page(page2);
    if (page3 != 0) {
        free_page(page3);
    }
    printf("   Freed all test pages\n");
    
    /* 显示最终状态 */
    printf("\nFinal state:\n");
    pmm_stats();
    
    printf("\nTest completed!\n");
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

/* 测试2：页表功能测试 */
void test_pagetable(void)
{
    pagetable_t pt;
    uint64 va, pa;
    pte_t *pte;
    void *test_page;
    
    printf("\n[Test B] Pagetable Functions\n");
    printf("=====================================\n");
    
    /* 创建页表 */
    printf("1. Creating pagetable...\n");
    pt = create_pagetable();
    if (pt == 0) {
        printf("   ERROR: Failed to create pagetable!\n");
        return;
    }
    printf("   ✓ Pagetable created at: 0x%x\n", (uint32)(uint64)pt);
    
    /* 分配一个物理页用于测试 */
    test_page = alloc_page();
    if (test_page == 0) {
        printf("   ERROR: Failed to allocate test page!\n");
        destroy_pagetable(pt);
        return;
    }
    pa = (uint64)test_page;
    printf("   Allocated test page at: 0x%x\n", (uint32)pa);
    
    /* 测试基本映射 */
    printf("\n2. Testing page mapping...\n");
    va = 0x1000000;  /* 虚拟地址：16MB */
    if (map_page(pt, va, pa, PTE_R | PTE_W) == 0) {
        printf("   ✓ Mapped va=0x%x to pa=0x%x\n", (uint32)va, (uint32)pa);
    } else {
        printf("   ERROR: Failed to map page!\n");
        free_page(test_page);
        destroy_pagetable(pt);
        return;
    }
    
    /* 测试地址转换（查找页表项） */
    printf("\n3. Testing address translation...\n");
    pte = walk_lookup(pt, va);
    if (pte == 0) {
        printf("   ERROR: walk_lookup() returned NULL!\n");
    } else {
        printf("   ✓ Found PTE at: 0x%x\n", (uint32)(uint64)pte);
        
        /* 检查页表项有效性 */
        if (*pte & PTE_V) {
            printf("   ✓ PTE is valid (V bit set)\n");
        } else {
            printf("   ERROR: PTE is not valid!\n");
        }
        
        /* 检查物理地址 */
        uint64 pte_pa = PTE_PPN(*pte);
        if (pte_pa == pa) {
            printf("   ✓ Physical address matches: 0x%x\n", pte_pa);
        } else {
            printf("   ERROR: Physical address mismatch! Expected 0x%x, got 0x%x\n", pa, pte_pa);
        }
        
        /* 检查权限位 */
        printf("\n4. Testing permission bits...\n");
        if (*pte & PTE_R) {
            printf("   ✓ Read permission set\n");
        } else {
            printf("   ERROR: Read permission not set!\n");
        }
        if (*pte & PTE_W) {
            printf("   ✓ Write permission set\n");
        } else {
            printf("   ERROR: Write permission not set!\n");
        }
        if (!(*pte & PTE_X)) {
            printf("   ✓ Execute permission not set (correct)\n");
        } else {
            printf("   ERROR: Execute permission should not be set!\n");
        }
    }
    
    /* 测试映射冲突检测 */
    printf("\n5. Testing duplicate mapping detection...\n");
    if (map_page(pt, va, pa, PTE_R | PTE_W) < 0) {
        printf("   ✓ Duplicate mapping correctly rejected\n");
    } else {
        printf("   ERROR: Duplicate mapping was allowed!\n");
    }
    
    /* 测试区域映射 */
    printf("\n6. Testing region mapping...\n");
    uint64 va2 = 0x2000000;
    uint64 pa2 = (uint64)alloc_page();
    if (pa2 == 0) {
        printf("   ERROR: Failed to allocate second test page!\n");
    } else {
        if (map_region(pt, va2, pa2, PGSIZE, PTE_R | PTE_X) == 0) {
            printf("   ✓ Mapped region [0x%x, 0x%x) to [0x%x, 0x%x)\n", 
                   (uint32)va2, (uint32)(va2 + PGSIZE), (uint32)pa2, (uint32)(pa2 + PGSIZE));
        } else {
            printf("   ERROR: Failed to map region!\n");
        }
    }
    
    /* 打印页表内容 */
    printf("\n7. Page table contents:\n");
    dump_pagetable(pt, 2);
    
    /* 清理 */
    printf("\n8. Cleaning up...\n");
    free_page(test_page);
    if (pa2 != 0) {
        free_page((void*)pa2);
    }
    destroy_pagetable(pt);
    printf("   ✓ Pagetable destroyed\n");
    
    printf("\nTest completed!\n");
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

/* 测试3：虚拟内存激活测试 */
void test_virtual_memory(void)
{
    printf("\n[Test C] Virtual Memory Activation\n");
    printf("=====================================\n");
    
    printf("1. Checking virtual memory status...\n");
    uint64 satp = r_satp();
    if (satp != 0) {
        printf("   ✓ Virtual memory is enabled (SATP=0x%x)\n", (uint32)satp);
    } else {
        printf("   ERROR: Virtual memory is not enabled!\n");
        return;
    }
    
    printf("\n2. Testing kernel code access...\n");
    /* 测试内核代码仍然可执行（通过函数调用） */
    void (*test_func)(void) = test_physical_memory;
    if ((uint64)test_func >= KERNBASE) {
        printf("   ✓ Kernel code address is in kernel space: 0x%x\n", 
               (uint32)(uint64)test_func);
    } else {
        printf("   ERROR: Kernel code address is not in kernel space!\n");
    }
    
    printf("\n3. Testing kernel data access...\n");
    /* 测试内核数据仍然可访问 */
    extern char _end[];
    if ((uint64)_end >= KERNBASE) {
        printf("   ✓ Kernel data address is in kernel space: 0x%x\n", (uint32)(uint64)_end);
    } else {
        printf("   ERROR: Kernel data address is not in kernel space!\n");
    }
    
    printf("\n4. Testing device access (UART)...\n");
    /* 测试UART设备访问 */
    volatile unsigned char *uart = (volatile unsigned char *)UART0;
    /* 读取LSR寄存器（不会改变状态） */
    unsigned char lsr = uart[5];
    printf("   ✓ UART LSR register readable: 0x%02x\n", lsr);
    
    printf("\n5. Testing page table lookup...\n");
    if (kernel_pagetable != 0) {
        /* 查找内核代码段的映射 */
        pte_t *pte = walk_lookup(kernel_pagetable, KERNBASE);
        if (pte != 0 && (*pte & PTE_V)) {
            printf("   ✓ Kernel code mapping found at KERNBASE\n");
            printf("      PTE value: 0x%x\n", (uint32)*pte);
            printf("      Physical address: 0x%x\n", (uint32)PTE_PPN(*pte));
        } else {
            printf("   ERROR: Kernel code mapping not found!\n");
        }
    } else {
        printf("   ERROR: Kernel pagetable is NULL!\n");
    }
    
    printf("\n6. Memory statistics after virtual memory activation:\n");
    pmm_stats();
    
    printf("\nTest completed!\n");
    for (int i = 0; i < 10; i++) {
        printf("\n");
    }
}

int main(void)
{
    char key;
    
    /* 输出启动信息 */
    printf("SPB\n");
    printf("=== RISC-V OS with Virtual Memory ===\n");
    printf("Virtual memory enabled!\n");
    printf("Press keys to test different functions\n");
    
    show_help();
    
    /* 主循环：等待键盘输入 */
    while (1) {
        printf("\n> ");  /* 提示符 */
        key = console_getc();  /* 等待并读取一个字符 */
        printf("%c\n", key);   /* 回显输入的字符 */
        
        switch (key) {
        case '1':
            test_cursor_positioning();
            break;
            
        case '2':
            test_clear_line();
            break;
            
        case '3':
            test_clear_screen();
            break;
            
        case '4':
            test_color_red();
            break;
            
        case '5':
            test_color_green();
            break;
            
        case '6':
            test_color_blue();
            break;
            
        case '7':
            test_printf_formats();
            break;
            
        case '8':
            printf("\n[Memory Statistics]\n");
            pmm_stats();
            for (int i = 0; i < 10; i++) {
                printf("\n");
            }
            break;
            
        case '9':
            printf("\n[Kernel Page Table]\n");
            if (kernel_pagetable != 0) {
                dump_pagetable(kernel_pagetable, 2);
            } else {
                printf("Kernel page table not initialized\n");
            }
            for (int i = 0; i < 10; i++) {
                printf("\n");
            }
            break;
            
        case 'a':
        case 'A':
            test_physical_memory();
            break;
            
        case 'b':
        case 'B':
            test_pagetable();
            break;
            
        case 'c':
        case 'C':
            test_virtual_memory();
            break;
            
        case 'h':
        case 'H':
            show_help();
            break;
            
        case 'q':
        case 'Q':
            printf("\nExiting...\n");
            printf("Goodbye!\n");
            return 0;
            
        default:
            printf("Unknown key: '%c'\n", key);
            printf("Press 'h' for help\n");
            break;
        }
    }
    
    return 0;
}
