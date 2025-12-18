/* kernel/printf.c
 * 格式化输出层
 * 参考 xv6 的 printf 实现，但大幅简化
 * 
 * 支持格式：
 * %d - 十进制整数（有符号）
 * %x - 十六进制整数（小写）
 * %s - 字符串
 * %c - 字符
 * %% - 百分号
 * 
 * 设计要点：
 * 1. 使用状态机解析格式字符串
 * 2. 非递归的数字转换（避免栈溢出）
 * 3. 正确处理 INT_MIN 边界情况
 */

/* 控制台层接口 */
extern void console_putc(char c);
extern void console_puts(const char *s);

/* 标准整数类型定义 */
typedef unsigned int uint;
typedef unsigned long ulong;

/* INT_MAX 和 INT_MIN 定义 */
#define INT_MAX  2147483647
#define INT_MIN  (-2147483648)

/*
 * 数字转换核心算法
 * 
 * 设计要点：
 * 1. 为什么要将负数转为正数处理？
 *    - 统一处理逻辑，避免重复代码
 *    - 正数转换更简单，不需要考虑符号位
 * 
 * 2. 如何避免递归导致的栈溢出？
 *    - 使用循环而非递归
 *    - 将数字转换为字符串后逆序输出
 * 
 * 3. 如何处理 INT_MIN？
 *    - INT_MIN 的绝对值比 INT_MAX 大1
 *    - 需要特殊处理：先处理最后一位，再处理其他位
 * 
 * 4. 字符数组的组织方式
 *    - 从低位到高位转换
 *    - 存储在数组中，然后逆序输出
 */
static void print_number(int num, int base, int sign)
{
    char digits[] = "0123456789abcdef";
    char buf[32];  /* 足够存储32位整数的字符串表示 */
    int i = 0;
    uint n;
    
    /* 处理符号 */
    if (sign && num < 0) {
        console_putc('-');
        /* 
         * 处理 INT_MIN 的特殊情况
         * INT_MIN = -2147483648
         * 如果直接取负会溢出，因为 2147483648 > INT_MAX
         */
        if (num == INT_MIN) {
            /* 先输出最后一位 */
            console_putc('2');
            n = 147483648;  /* INT_MIN 的绝对值去掉最高位 */
        } else {
            n = -num;  /* 将负数转为正数 */
        }
    } else {
        n = (uint)num;
    }
    
    /* 转换为字符串（从低位到高位） */
    if (n == 0) {
        buf[i++] = '0';
    } else {
        while (n > 0) {
            buf[i++] = digits[n % base];
            n /= base;
        }
    }
    
    /* 逆序输出（从高位到低位） */
    while (i > 0) {
        console_putc(buf[--i]);
    }
}

/*
 * 格式化输出函数
 * 
 * 解析流程（状态机）：
 * 1. 普通字符：直接输出
 * 2. 遇到 %：进入格式处理状态
 * 3. 解析格式符：d, x, s, c, %
 * 4. 提取对应参数并格式化输出
 * 5. 处理未知格式符：原样输出
 * 
 * 与 xv6 的异同：
 * - 相同：都使用状态机解析，都支持基本格式
 * - 不同：xv6 支持更多格式（%p, %u等），本实现更简化
 */
/* RISC-V 64位调用约定：
 * - 前8个参数通过寄存器 a0-a7 传递
 * - a0 是第一个参数（fmt）
 * - a1-a7 是后续参数
 * - 更多参数在栈上
 */

/* 使用内联汇编获取寄存器参数的辅助函数 */
static inline void get_reg_args(long *args)
{
    __asm__ volatile (
        "sd a1, 0(%0)\n\t"
        "sd a2, 8(%0)\n\t"
        "sd a3, 16(%0)\n\t"
        "sd a4, 24(%0)\n\t"
        "sd a5, 32(%0)\n\t"
        "sd a6, 40(%0)\n\t"
        "sd a7, 48(%0)\n\t"
        :
        : "r"(args)//输入约束，r 表示通用寄存器
        : "memory"//输出约束，memory 表示内存
    );
}

int printf(const char *fmt, ...)
{
    /* 可变参数处理 - RISC-V 64位调用约定 */
    /* a0 = fmt (第一个参数) */
    /* a1-a7 = 其他参数（如果有） */
    /* 更多参数在栈上 */
    long reg_args[7];  /* a1-a7 */
    long *stack_args;
    int arg_index = 0;
    
    /* 获取寄存器参数 */
    get_reg_args(reg_args);
    
    /* 计算栈参数位置 */
    stack_args = (long*)((char*)&fmt + ((sizeof(fmt) + 7) & ~7));
    
    const char *p;
    int c;
    
    if (fmt == 0) {
        return 0;
    }
    
    for (p = fmt; (c = *p) != 0; p++) {
        if (c != '%') {
            /* 普通字符：直接输出 */
            console_putc(c);
            continue;
        }
        
        /* 遇到 %，解析格式符 */
        c = *++p;
        if (c == 0) {
            /* 格式字符串结束，输出 % 并退出 */
            console_putc('%');
            break;
        }
        
        switch (c) {
        case 'd':
            /* 十进制整数 */
            {
                long val = (arg_index < 7) ? reg_args[arg_index++] : stack_args[arg_index++ - 7];
                print_number((int)val, 10, 1);
            }
            break;
            
        case 'x':
            /* 十六进制整数 */
            {
                long val = (arg_index < 7) ? reg_args[arg_index++] : stack_args[arg_index++ - 7];
                print_number((int)val, 16, 0);
            }
            break;
            
        case 's':
            /* 字符串 */
            {
                long val = (arg_index < 7) ? reg_args[arg_index++] : stack_args[arg_index++ - 7];
                char *s = (char*)val;
                console_puts(s);
            }
            break;
            
        case 'c':
            /* 字符 */
            {
                long val = (arg_index < 7) ? reg_args[arg_index++] : stack_args[arg_index++ - 7];
                console_putc((char)val);
            }
            break;
            
        case '%':
            /* 百分号 */
            console_putc('%');
            break;
            
        default:
            /* 未知格式符：原样输出 % 和字符 */
            console_putc('%');
            console_putc(c);
            break;
        }
    }
    
    return 0;  /* 简化版，不返回实际输出字符数 */
}

/*
 * 格式化输出到缓冲区
 * 简化版实现
 */
int sprintf(char *buf, const char *fmt, ...)
{
    /* 简化实现：暂时不支持 */
    (void)buf;
    (void)fmt;
    return 0;
}

/*
 * 清屏功能
 * 使用 ANSI 转义序列：\033[2J 清除整个屏幕
 *                  \033[H  将光标移到左上角
 */
void clear_screen(void)
{
    /* 清除整个屏幕 */
    console_putc('\033');
    console_putc('[');
    console_putc('2');
    console_putc('J');
    
    /* 光标回到左上角 */
    console_putc('\033');
    console_putc('[');
    console_putc('H');
}

/*
 * 带颜色的格式化输出（扩展功能）
 * 使用 ANSI 转义序列设置颜色
 */
void printf_color(int color, const char *fmt, ...)
{
    /* 设置颜色 */
    console_putc('\033');
    console_putc('[');
    console_putc('3');
    console_putc('0' + color);  /* 30-37 是前景色 */
    console_putc('m');
    
    /* 调用 printf - 使用正确的可变参数处理 */
    long reg_args[7];  /* a1-a7 */
    long *stack_args;
    int arg_index = 0;
    
    /* 获取寄存器参数（跳过 color 参数，从 fmt 开始） */
    get_reg_args(reg_args);
    /* fmt 在 a1，所以第一个实际参数在 a2 */
    arg_index = 1;  /* 跳过 fmt，从第一个实际参数开始 */
    
    /* 计算栈参数位置 */
    stack_args = (long*)((char*)&fmt + ((sizeof(fmt) + 7) & ~7));
    
    /* 手动解析格式字符串并输出 */
    const char *p;
    int c;
    
    if (fmt == 0) {
        console_putc('\033');
        console_putc('[');
        console_putc('0');
        console_putc('m');
        return;
    }
    
    for (p = fmt; (c = *p) != 0; p++) {
        if (c != '%') {
            console_putc(c);
            continue;
        }
        
        c = *++p;
        if (c == 0) {
            console_putc('%');
            break;
        }
        
        switch (c) {
        case 'd':
            {
                long val = (arg_index < 7) ? reg_args[arg_index++] : stack_args[arg_index++ - 7];
                print_number((int)val, 10, 1);
            }
            break;
        case 'x':
            {
                long val = (arg_index < 7) ? reg_args[arg_index++] : stack_args[arg_index++ - 7];
                print_number((int)val, 16, 0);
            }
            break;
        case 's':
            {
                long val = (arg_index < 7) ? reg_args[arg_index++] : stack_args[arg_index++ - 7];
                char *s = (char*)val;
                console_puts(s);
            }
            break;
        case 'c':
            {
                long val = (arg_index < 7) ? reg_args[arg_index++] : stack_args[arg_index++ - 7];
                console_putc((char)val);
            }
            break;
        case '%':
            console_putc('%');
            break;
        default:
            console_putc('%');
            console_putc(c);
            break;
        }
    }
    
    /* 重置颜色 */
    console_putc('\033');
    console_putc('[');
    console_putc('0');
    console_putc('m');
}

/* 颜色定义 */
#define COLOR_BLACK   0
#define COLOR_RED     1
#define COLOR_GREEN   2
#define COLOR_YELLOW  3
#define COLOR_BLUE    4
#define COLOR_MAGENTA 5
#define COLOR_CYAN    6
#define COLOR_WHITE   7

