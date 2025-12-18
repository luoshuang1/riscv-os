#include "console.h"
#include "uart.h"
#include "printf.h"

//初始化控制台系统
void console_init(void) {
    uart_init();        // 初始化UART硬件
    console_clear();    // 清屏，准备控制台环境
}

//向控制台输出单个字符
void console_putc(char c) {
    uart_putc(c);  // 委托给UART硬件层处理
}

/*
 * 向控制台输出字符串
 * 参数：s - 要输出的字符串指针
 */
void console_puts(const char *s) {
    if (!s) return;  // 空指针保护，防止程序崩溃

    // 调用UART字符串输出函数
    // 注意：uart_puts接受char*，这里需要类型转换
    uart_puts((char *)s);
}

/*
 * 清屏操作
  发送ANSI清屏序列，清除屏幕内容并移动光标到左上角
 */
void console_clear(void) {
    console_puts(ANSI_CLEAR_SCREEN);  // 发送清屏ANSI序列
}

/*
 * 设置文本和背景颜色
 * 发送ANSI颜色控制序列，设置文本颜色和背景颜色
 * 参数：fg_color - 前景颜色代码（30-37）
 *       bg_color - 背景颜色代码（40-47）
 */
void console_set_color(uint8_t fg_color, uint8_t bg_color) {
    char color_sequence[16];  // ANSI颜色序列缓冲区
    
    // 格式化ANSI颜色控制序列：\033[<fg>;<bg>m
    sprintf(color_sequence, "\033[%d;%dm", fg_color, bg_color);
    
    // 发送颜色控制序列到控制台
    console_puts(color_sequence);
}