/* kernel/uart.c
 * UART 16550 串口驱动
 * 参考 xv6 但大幅简化
 */

#define UART_BASE 0x10000000

/* UART 16550 寄存器定义 */
#define UART_RBR (UART_BASE + 0)  /* Receive Buffer Register - 接收数据寄存器（读取时） */
#define UART_THR (UART_BASE + 0)  /* Transmit Holding Register - 发送数据寄存器（写入时） */
#define UART_LSR (UART_BASE + 5)  /* Line Status Register - 状态寄存器 */

/* LSR 位定义 */
#define LSR_THRE (1 << 5)  /* Transmit Holding Register Empty - 发送缓冲区空 */
#define LSR_DR   (1 << 0)  /* Data Ready - 接收缓冲区有数据 */

/*
 * UART 16550 的基本寄存器说明：
 * 
 * THR (Transmit Holding Register, 0x10000000):
 *   - 写入一个字节到这个寄存器，UART会将其发送出去
 *   - 只有在LSR的THRE位为1时才能写入
 * 
 * LSR (Line Status Register, 0x10000005):
 *   - 第5位（THRE）：如果为1，表示发送缓冲区空，可以发送新数据
 *   - 如果为0，表示上一个字符还在发送中，需要等待
 */

/*
 * 输出一个字符
 * 为什么需要检查LSR的THRE位？
 * 答：UART是串行设备，发送一个字符需要时间。
 * 如果在上一个字符还没发送完时就写入新字符，新字符可能会丢失。
 * 检查THRE位确保发送缓冲区为空，可以安全地发送下一个字符。
 */
void uart_putc(char c)
{
    volatile unsigned char *lsr = (volatile unsigned char *)UART_LSR;
    volatile unsigned char *thr = (volatile unsigned char *)UART_THR;
    
    /* 等待发送缓冲区为空 */
    while ((*lsr & LSR_THRE) == 0) {
        /* 忙等待 */
    }
    
    /* 发送字符 */
    *thr = c;
}

/*
 * 输出字符串
 */
void uart_puts(char *s)
{
    while (*s) {
        uart_putc(*s);
        s++;
    }
}

/*
 * 读取一个字符（阻塞）
 * 等待直到有数据可读
 */
char uart_getc(void)
{
    volatile unsigned char *lsr = (volatile unsigned char *)UART_LSR;
    volatile unsigned char *rbr = (volatile unsigned char *)UART_RBR;
    
    /* 等待接收缓冲区有数据 */
    while ((*lsr & LSR_DR) == 0) {
        /* 忙等待 */
    }
    
    /* 读取字符 */
    return (char)*rbr;
}

/*
 * 检查是否有字符可读（非阻塞）
 * 返回：1=有数据，0=无数据
 */
int uart_has_data(void)
{
    volatile unsigned char *lsr = (volatile unsigned char *)UART_LSR;
    return (*lsr & LSR_DR) != 0;
}

