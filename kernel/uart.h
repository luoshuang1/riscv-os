/*
 * UART串口通信头文件
 * 功能：定义UART硬件抽象层接口
*/

#ifndef UART_H
#define UART_H

/* ========== UART硬件抽象层接口函数 ========== */

//向UART发送单个字符
void uart_putc(char c);

//向UART发送字符串
void uart_puts(char *s);

//阻塞式读取一个字符
int uart_getc(void);

//初始化UART硬件
void uart_init();

/* ========== 标准C库兼容接口 ========== */

//标准C库puts函数
//int puts(const char *s);

//标准C库putchar函数
//int putchar(int c);

#endif