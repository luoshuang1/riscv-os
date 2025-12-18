/*
 * 格式化输出函数实现文件
 * 功能：实现printf和sprintf函数，支持多种格式符
 * 作者：操作系统课程设计
 * 版本：v1.0
 */

#include "printf.h"
#include "console.h"
#include "string.h"
#include <stdarg.h>
#include <stdint.h>

/* ========== 内部辅助函数和常量 ========== */

// 数字字符查找表，用于不同进制的数字转换
static const char digit_chars[] = "0123456789abcdef";

/*
 * 数字格式化输出函数
 * 功能：将数字按指定进制、符号、宽度格式化输出到控制台
 * 参数：num - 要输出的数字
 *       base - 进制（2-16）
 *       sign - 是否处理符号（1=处理，0=不处理）
 *       width - 最小输出宽度
 *       zero_pad - 是否用0填充（1=用0，0=用空格）
 */
static void print_num(int64_t num, int base, int sign, int width, int zero_pad) {
    char digit_buffer[20];  // 数字转换缓冲区，足够存放64位二进制数
    int digit_count = 0;    // 数字位数计数器

    // 处理负数：输出负号并取绝对值
    if (sign && num < 0) {
        console_putc('-');
        num = -num;
    }

    // 特殊处理INT64_MIN（-2^63）
    // 因为INT64_MIN的绝对值无法用int64_t表示，需要特殊处理
    if (num == INT64_MIN) {
        digit_buffer[digit_count++] = '8';  // -2^63的最后一位是8
        num = INT64_MAX / base;             // 处理剩余位数
    }

    // 数字进制转换：将数字转换为指定进制的字符串
    do {
        digit_buffer[digit_count++] = digit_chars[num % base];
    } while ((num /= base) > 0);

    // 宽度填充：在数字前添加填充字符
    while (digit_count < width) {
        console_putc(zero_pad ? '0' : ' ');
        width--;
    }

    // 逆序输出：因为转换时是倒序存储的，需要逆序输出
    while (--digit_count >= 0) {
        console_putc(digit_buffer[digit_count]);
    }
}

/*
 * 数字格式化写入缓冲区函数
 * 功能：将数字按指定进制和符号格式化写入字符串缓冲区
 * 参数：buf - 目标缓冲区指针
 *       num - 要格式化的数字
 *       base - 进制（2-16）
 *       sign - 是否处理符号（1=处理，0=不处理）
 * 返回值：写入缓冲区的字符数
 */
static int write_num(char *buf, int64_t num, int base, int sign) {
    char temp_buffer[20];  // 临时转换缓冲区
    int digit_index = 0;   // 数字位索引
    int written_count = 0; // 已写入字符计数

    // 处理负数：写入负号并取绝对值
    if (sign && num < 0) {
        *buf++ = '-';
        written_count++;
        num = -num;
    }

    // 数字进制转换：将数字转换为指定进制的字符串
    do {
        temp_buffer[digit_index++] = digit_chars[num % base];
    } while ((num /= base) > 0);

    // 逆序写入：因为转换时是倒序存储的，需要逆序写入缓冲区
    while (--digit_index >= 0) {
        *buf++ = temp_buffer[digit_index];
        written_count++;
    }
    return written_count;
}

/*
 * 安全字符串输出函数
 * 功能：安全地输出字符串到控制台，处理空指针情况
 * 参数：s - 要输出的字符串指针
 */
static void print_str(const char *s) {
    if (!s) s = "(null)";  // 空指针保护，输出"(null)"
    while (*s) console_putc(*s++);
}

/*
 * 格式化输出到控制台函数
 * 功能：类似标准C库的printf函数，支持多种格式符和宽度控制
 * 支持的格式符：%d(有符号十进制), %u(无符号十进制), %x(十六进制), %s(字符串), %c(字符), %%(百分号)
 * 支持的修饰符：数字宽度(如%5d), 零填充(如%05d)
 * 参数：fmt - 格式字符串
 *       ... - 可变参数列表
 * 返回值：输出的字符数（当前实现返回0）
 */
int printf(const char *fmt, ...) {
    va_list arg_list;  // 可变参数列表
    va_start(arg_list, fmt);  // 初始化参数列表

    // 逐字符处理格式字符串
    while (*fmt) {
        // 普通字符直接输出
        if (*fmt != '%') {
            console_putc(*fmt++);
            continue;
        }

        fmt++; // 跳过'%'字符

        // 解析格式修饰符
        int field_width = 0;    // 字段宽度
        int zero_padding = 0;   // 零填充标志

        // 处理零填充修饰符（如%05d）
        if (*fmt == '0') {
            zero_padding = 1;
            fmt++;
        }
        
        // 处理数字宽度修饰符（如%5d）
        while (*fmt >= '0' && *fmt <= '9') {
            field_width = field_width * 10 + (*fmt++ - '0');
        }

        // 根据格式符处理不同类型的参数
        switch (*fmt++) {
            case 'd':  // 有符号十进制整数
                print_num(va_arg(arg_list, int), 10, 1, field_width, zero_padding); 
                break;
            case 'u':  // 无符号十进制整数
                print_num(va_arg(arg_list, unsigned), 10, 0, field_width, zero_padding);
                break;
            case 'x':  // 十六进制整数
                print_num(va_arg(arg_list, unsigned), 16, 0, field_width, zero_padding); 
                break;
            case 's':  // 字符串
                print_str(va_arg(arg_list, char*)); 
                break;
            case 'c':  // 单个字符
                console_putc(va_arg(arg_list, int)); 
                break;
            case '%':  // 百分号字符
                console_putc('%'); 
                break;
            default:   // 无效格式符，原样输出
                console_putc('%');
                console_putc(fmt[-1]);
        }
    }

    va_end(arg_list);  // 清理参数列表
    return 0;  // 当前实现不返回实际字符数
}

/*
 * 格式化输出到字符串缓冲区函数
 * 功能：类似标准C库的sprintf函数，将格式化结果写入缓冲区
 * 参数：buf - 目标字符串缓冲区
 *       fmt - 格式字符串
 *       ... - 可变参数列表
 * 返回值：写入缓冲区的字符数
 */
int sprintf(char *buf, const char *fmt, ...) {
    va_list arg_list;     // 可变参数列表
    char *buffer_start = buf;  // 保存缓冲区起始位置
    va_start(arg_list, fmt);   // 初始化参数列表

    // 逐字符处理格式字符串
    while (*fmt) {
        // 普通字符直接写入缓冲区
        if (*fmt != '%') {
            *buf++ = *fmt++;
            continue;
        }

        fmt++; // 跳过'%'字符
        
        // 根据格式符处理不同类型的参数
        switch (*fmt++) {
            case 'd':  // 有符号十进制整数
                buf += write_num(buf, va_arg(arg_list, int), 10, 1); 
                break;
            case 'u':  // 无符号十进制整数
                buf += write_num(buf, va_arg(arg_list, unsigned), 10, 0); 
                break;
            case 'x':  // 十六进制整数
                buf += write_num(buf, va_arg(arg_list, unsigned), 16, 0); 
                break;
            case 's':  // 字符串
                {
                    char *str_ptr = va_arg(arg_list, char*);
                    if (!str_ptr) str_ptr = "(null)";  // 空指针保护
                    buf += strlen(strcpy(buf, str_ptr));
                }
                break;
            case 'c':  // 单个字符
                *buf++ = va_arg(arg_list, int); 
                break;
            case '%':  // 百分号字符
                *buf++ = '%'; 
                break;
            default:   // 无效格式符，原样输出
                *buf++ = '%';
                *buf++ = fmt[-1];
        }
    }

    *buf = '\0';        // 字符串结束符
    va_end(arg_list);   // 清理参数列表
    return buf - buffer_start;  // 返回写入的字符数
}

/*
 * 系统紧急错误处理函数
 * 功能：输出错误信息并挂起系统，用于处理致命错误
 * 参数：s - 错误信息字符串（可为NULL）
 */
void panic(const char *s) {
    printf("PANIC: %s\n", s ? s : "Unknown error");  // 输出错误信息
    for(;;);  // 无限循环，挂起系统
}