/* kernel/main.c
 * C 主函数
 * 
 * 设计考虑：
 * 1. 函数名可以不是main，与链接脚本保持一致
 *    这里使用main，在entry.S中调用
 * 2. 程序结束后自动退出
 *    显示"Hello OS"后，main返回，程序正常退出
 */

/* 外部符号，由链接脚本定义 */
extern char _bss_start[];
extern char _bss_end[];
extern char _etext[];
extern char _edata[];
extern char _end[];

/* 串口函数声明 */
void uart_putc(char c);
void uart_puts(char *s);

int main(void)
{
    /* 输出启动信息 */
    uart_puts("Hello OS\n");
    
    /* 程序正常退出 */
    return 0;
}

