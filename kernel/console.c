/* kernel/console.c
 * 控制台层 - 介于硬件层和格式化层之间
 * 参考 xv6 的 consputc 设计
 * 
 * 分层架构：
 * printf() -> console_putc() -> uart_putc() -> 硬件寄存器
 * 
 * 职责：
 * 1. 提供统一的控制台输出接口
 * 2. 可以在这里添加缓冲区、锁等机制
 * 3. 为格式化层提供稳定的输出接口
 */

/* 硬件层接口声明 */
extern void uart_putc(char c);
extern char uart_getc(void);
extern int uart_has_data(void);

/*
 * 控制台输出单个字符
 * 这是控制台层的基础接口
 * 与 xv6 的 consputc() 类似
 */
void console_putc(char c)
{
    /* 直接调用硬件层 */
    uart_putc(c);
}

/*
 * 控制台读取单个字符（阻塞）
 */
char console_getc(void)
{
    return uart_getc();
}

/*
 * 检查是否有字符可读（非阻塞）
 */
int console_has_data(void)
{
    return uart_has_data();
}

/*
 * 控制台输出字符串
 * 与 xv6 的设计类似，但更简化
 */
void console_puts(const char *s)
{
    if (s == 0) {
        /* 处理 NULL 指针 */
        console_putc('(');
        console_putc('n');
        console_putc('u');
        console_putc('l');
        console_putc('l');
        console_putc(')');
        return;
    }
    
    while (*s) {
        console_putc(*s);
        s++;
    }
}

/*
 * 清除当前行
 * 使用 ANSI 转义序列：\033[K
 */
void console_clear_line(void)
{
    console_putc('\033');
    console_putc('[');
    console_putc('K');
}

/*
 * 光标定位
 * 使用 ANSI 转义序列：\033[row;colH
 */
void console_goto_xy(int row, int col)
{
    console_putc('\033');//ESC字符
    console_putc('[');
    
    /* 输出行号 */
    if (row >= 10) {
        console_putc('0' + (row / 10));//十位
    }
    console_putc('0' + (row % 10));//个位
    
    console_putc(';');
    
    /* 输出列号 */
    if (col >= 10) {
        console_putc('0' + (col / 10));
    }
    console_putc('0' + (col % 10));
    
    console_putc('H');
}

/*
 * 光标相对移动 - 向上移动n行
 * 使用 ANSI 转义序列：\033[nA
 */
void console_cursor_up(int n)
{
    console_putc('\033');
    console_putc('[');
    
    /* 输出移动行数 */
    if (n >= 100) {
        console_putc('0' + (n / 100));
    }
    if (n >= 10) {
        console_putc('0' + ((n / 10) % 10));
    }
    console_putc('0' + (n % 10));
    
    console_putc('A');
}

/*
 * 光标相对移动 - 移动到行首
 * 使用 ANSI 转义序列：\033[G 或 \r
 */
void console_cursor_home(void)
{
    console_putc('\r');  /* 回车符，移动到当前行首 */
}

