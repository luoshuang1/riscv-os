# Task2: 内核 printf 与清屏功能实现

## 项目简介

这是操作系统内核实验的第二个任务，实现了功能完整的内核printf格式化输出和清屏功能。系统采用三层架构设计（格式化层、控制台层、硬件层），支持多种格式符输出、ANSI转义序列控制、颜色输出等扩展功能。

## 功能特性

- ✅ 完整的printf格式化输出（%d, %x, %s, %c, %%）
- ✅ 正确的INT_MIN边界值处理
- ✅ 清屏功能（基于ANSI转义序列）
- ✅ 光标控制和行清除功能
- ✅ 颜色输出（扩展功能）
- ✅ 交互式测试程序
- ✅ 三层架构设计（格式化层、控制台层、硬件层）

## 环境要求

- **操作系统**: Ubuntu 22.04 LTS 或类似Linux发行版
- **工具链**: `riscv64-unknown-elf-gcc` (RISC-V交叉编译工具链)
- **模拟器**: `qemu-system-riscv64` (版本 5.0+)
- **调试工具**: `gdb-multiarch` (可选，用于调试)

### 安装依赖

参考task1的README，安装相同的依赖。

## 快速开始

### 编译

```bash
cd task2
make
```

编译成功后，会生成以下文件：
- `kernel.elf` - ELF格式的可执行文件
- `kernel.bin` - 二进制格式文件
- `kernel/*.o` - 目标文件

### 运行

```bash
make run
```

**预期输出**：
```
SPB
=== Interactive Keyboard Test ===
Press keys to test different functions

=== Keyboard Test Menu ===
Press a key to test:
  '1' - Test cursor positioning
  '2' - Test clear line
  '3' - Test clear screen
  '4' - Test color output (RED)
  '5' - Test color output (GREEN)
  '6' - Test color output (BLUE)
  '7' - Test printf formats (%d, %x, %s, %c, %%)
  'h' - Show this help
  'q' - Quit
==========================

> 
```

**交互式测试**：
- 按 `1` - 测试光标定位
- 按 `2` - 测试清除行
- 按 `3` - 测试清屏
- 按 `4` - 测试红色输出
- 按 `5` - 测试绿色输出
- 按 `6` - 测试蓝色输出
- 按 `7` - 测试所有printf格式
- 按 `h` - 显示帮助
- 按 `q` - 退出程序

### 清理

```bash
make clean
```

## 目录结构

```
task2/
├── kernel/
│   ├── entry.S      # 启动汇编代码
│   ├── main.c       # C语言主函数（交互式测试）
│   ├── uart.c       # UART串口驱动（硬件层）
│   ├── console.c    # 控制台层（中间层）
│   ├── printf.c     # printf格式化输出（格式化层）
│   └── kernel.ld    # 链接脚本
├── Makefile         # 构建脚本
├── README.md        # 本文件
└── report.md        # 实验报告
```

## 系统架构

```
printf() -> console_putc() -> uart_putc() -> 硬件寄存器
```

**三层架构**：
1. **格式化层** (`printf.c`): 处理格式字符串和参数解析
2. **控制台层** (`console.c`): 提供统一的输出接口
3. **硬件层** (`uart.c`): 直接操作UART硬件寄存器

## 支持的格式符

- `%d` - 十进制整数（有符号）
- `%x` - 十六进制整数（小写）
- `%s` - 字符串
- `%c` - 字符
- `%%` - 百分号

## 扩展功能

### 清屏功能

```c
clear_screen();  // 清除整个屏幕，光标回到左上角
```

### 光标控制

```c
console_goto_xy(row, col);      // 光标定位到指定位置
console_clear_line();           // 清除当前行
console_cursor_up(n);           // 光标向上移动n行
console_cursor_home();          // 光标移动到行首
```

### 颜色输出

```c
printf_color(COLOR_RED, "Error: %d errors\n", 42);
printf_color(COLOR_GREEN, "Success: %s\n", "Task");
printf_color(COLOR_BLUE, "Info: 0x%x\n", 0x12345678);
```

**支持的颜色**：
- `COLOR_BLACK` (0)
- `COLOR_RED` (1)
- `COLOR_GREEN` (2)
- `COLOR_YELLOW` (3)
- `COLOR_BLUE` (4)
- `COLOR_MAGENTA` (5)
- `COLOR_CYAN` (6)
- `COLOR_WHITE` (7)

## 调试方法

### 使用GDB调试

**终端1** - 启动QEMU并等待调试器连接：
```bash
make debug
```

**终端2** - 启动GDB：
```bash
riscv64-unknown-elf-gdb kernel.elf
(gdb) target remote :1234
(gdb) b printf          # 在printf函数设置断点
(gdb) c                 # 继续执行
(gdb) layout src        # 显示源代码
(gdb) si                # 单步执行
```

### 查看内存布局

```bash
make check-layout
```

## 测试用例

### 基本格式化测试

```c
printf("Integer: %d\n", 42);
printf("Negative: %d\n", -123);
printf("Hex: 0x%x\n", 0xABC);
printf("String: %s\n", "Hello");
printf("Char: %c\n", 'X');
printf("Percent: %%\n");
```

### 边界值测试

```c
printf("INT_MAX: %d\n", 2147483647);
printf("INT_MIN: %d\n", -2147483648);
printf("Zero: %d\n", 0);
```

### 清屏测试

```c
// 填充屏幕
for (int i = 1; i <= 10; i++) {
    printf("Line %d\n", i);
}
// 清屏
clear_screen();
printf("Screen cleared!\n");
```

## 常见问题

### Q: printf输出参数值不正确
**A**: 检查RISC-V调用约定是否正确实现。前8个参数在寄存器a0-a7中，更多参数在栈上。

### Q: INT_MIN输出错误
**A**: INT_MIN需要特殊处理，不能直接取负。参考代码中的`print_number()`函数。

### Q: 颜色输出不显示
**A**: 确保终端支持ANSI转义序列。某些终端可能不支持颜色输出。

### Q: 清屏功能不工作
**A**: 确保终端支持ANSI转义序列。某些终端可能不支持清屏命令。

## 技术要点

### 可变参数处理

由于RISC-V 64位调用约定，前8个参数通过寄存器传递，更多参数在栈上。本实现手动处理可变参数，不使用标准库的`va_list`。

### INT_MIN处理

INT_MIN = -2147483648，直接取负会溢出。需要特殊处理：先输出最高位'2'，再处理剩余部分。

### 非递归数字转换

使用循环而非递归，避免栈溢出。先将数字转换为字符串（从低位到高位），再逆序输出（从高位到低位）。

## 参考资源

- [RISC-V调用约定](https://riscv.org/wp-content/uploads/2015/01/riscv-calling.pdf)
- [ANSI转义序列](https://en.wikipedia.org/wiki/ANSI_escape_code)
- [xv6-riscv源码](https://github.com/mit-pdos/xv6-riscv)
- [xv6手册](https://pdos.csail.mit.edu/6.828/2025/xv6/book-riscv-rev5.pdf)

## 实验报告

详细的实验报告请查看 [report.md](./report.md)，包含：
- 技术设计说明
- 关键代码实现
- 测试验证结果
- 问题与总结
- 思考题回答

---

仓库 https://gitee.com/luoshuang148/riscv-os.git

