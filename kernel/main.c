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

int main(void)
{
    char key;
    
    /* 输出启动信息 */
    printf("SPB\n");
    printf("=== Interactive Keyboard Test ===\n");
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
