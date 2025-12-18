/*
 * UART串口通信实现文件
 * 功能：实现UART硬件抽象层，提供字符和字符串输出功能
*/

#include "types.h"
#include "uart.h"

/* ========== 硬件寄存器定义 ========== */
#define UART_BASE 0x10000000  // QEMU virt机器的UART基地址

/* UART寄存器偏移定义 */
#define UART_THR_OFFSET 0     // 发送保持寄存器（Transmit Holding Register）
#define UART_RHR_OFFSET 0     // 接收保持寄存器（Receive Holding Register，与THR共享）
#define UART_LSR_OFFSET 5     // 线路状态寄存器（Line Status Register）
#define UART_LCR_OFFSET 3     // 线路控制寄存器（Line Control Register）

/* UART状态位定义 */
#define LSR_THRE_MASK 0x20    // 发送保持寄存器空标志位（bit 5）
#define LSR_RX_READY  0x01    // 数据就绪标志

/* ========== UART硬件抽象层实现 ========== */

/*
 * 向UART发送单个字符
 * 参数：c - 要发送的字符
*/
void uart_putc(char c) {
    volatile uint8_t *uart_base = (volatile uint8_t *)UART_BASE;
    volatile uint8_t *lsr_reg = uart_base + UART_LSR_OFFSET;  // 获取LSR寄存器地址

    // 轮询等待发送保持寄存器空闲（THRE=1）
    while ((*lsr_reg & LSR_THRE_MASK) == 0);
    
    // 将字符写入发送保持寄存器
    *uart_base = c;
}

/*
 * 从UART读取单个字符（阻塞）
 * 返回值：读取到的字符，或-1表示硬件无响应
 */
int uart_getc(void) {
    volatile uint8_t *uart_base = (volatile uint8_t *)UART_BASE;
    volatile uint8_t *lsr_reg = uart_base + UART_LSR_OFFSET;

    while ((*lsr_reg & LSR_RX_READY) == 0)
        ;

    return *(uart_base + UART_RHR_OFFSET);
}

/*
 * 向UART发送字符串
 * 参数：s - 要发送的字符串指针
*/
void uart_puts(char *s) {
    while (*s) {
        uart_putc(*s++);  // 发送当前字符并移动指针
    }
}

/*
 * 初始化UART硬件
 * 功能：配置UART为8N1模式（8位数据，无校验，1停止位）
*/
void uart_init() {
    volatile uint8_t *uart_base = (volatile uint8_t *)UART_BASE;
    volatile uint8_t *lcr_reg = uart_base + UART_LCR_OFFSET;  // 获取LCR寄存器地址

    // 配置UART为8N1模式
    // 0x03 = 8位数据长度，无校验位，1个停止位
    *lcr_reg = 0x03;
}

// int puts(const char *s) {
//     while(*s) uart_putc(*s++);
//     uart_putc('\n');
//     return 0;
// }

// int putchar(int c) {
//     uart_putc(c);
//     return c;
// }