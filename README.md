# Task1: RISC-V 引导与裸机启动

## 项目简介

这是操作系统内核实验的第一个任务，实现了RISC-V裸机启动的最小系统。系统从CPU上电开始，通过汇编代码完成栈设置、BSS段清零等初始化工作，然后跳转到C语言主函数，最终通过UART串口输出"Hello OS"。

## 功能特性

- ✅ RISC-V 64位裸机启动
- ✅ 栈空间初始化（4KB）
- ✅ BSS段自动清零
- ✅ UART串口输出
- ✅ 汇编与C代码协同工作

## 环境要求

- **操作系统**: Ubuntu 22.04 LTS 或类似Linux发行版
- **工具链**: `riscv64-unknown-elf-gcc` (RISC-V交叉编译工具链)
- **模拟器**: `qemu-system-riscv64` (版本 5.0+)
- **调试工具**: `gdb-multiarch` (可选，用于调试)

### 安装依赖

```bash
# Ubuntu/Debian
sudo apt-get update
sudo apt-get install -y build-essential git qemu-system-misc gdb-multiarch

# 安装RISC-V工具链（如果未安装）
# 方法1: 使用预编译包
wget https://github.com/riscv-collab/riscv-gnu-toolchain/releases/download/2023.07.07/riscv64-elf-ubuntu-20.04-gcc-nightly-2023.07.07-nightly.tar.gz
sudo tar -xzf riscv64-elf-ubuntu-20.04-gcc-nightly-2023.07.07-nightly.tar.gz -C /opt/
echo 'export PATH="/opt/riscv/bin:$PATH"' >> ~/.bashrc
source ~/.bashrc

# 方法2: 使用包管理器（可能版本较旧）
sudo apt-get install gcc-riscv64-unknown-elf
```

## 快速开始

### 编译

```bash
cd task1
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
Hello OS
```

**输出说明**：
- `S` - 启动标记（Start）
- `P` - 栈设置完成（Stack Pointer）
- `B` - BSS段清零完成（BSS cleared）
- `Hello OS` - C函数输出的字符串

### 清理

```bash
make clean
```

## 目录结构

```
task1/
├── kernel/
│   ├── entry.S      # 启动汇编代码（栈设置、BSS清零、跳转C函数）
│   ├── main.c       # C语言主函数（输出"Hello OS"）
│   ├── uart.c       # UART串口驱动（字符输出）
│   └── kernel.ld    # 链接脚本（内存布局定义）
├── Makefile         # 构建脚本
├── README.md        # 本文件
└── report.md        # 实验报告
```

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
(gdb) b _entry          # 在入口处设置断点
(gdb) c                  # 继续执行
(gdb) layout asm        # 显示汇编代码
(gdb) si                 # 单步执行
```

### 查看内存布局

```bash
make check-layout
```

这会显示：
- 各个段（.text, .data, .bss）的内存布局
- 关键符号（_entry, stack_top, _bss_start等）的地址

## 核心文件说明

### `kernel/entry.S`
启动入口汇编代码，负责：
- 设置栈指针
- 清零BSS段
- 跳转到C主函数

### `kernel/main.c`
C语言主函数，调用UART输出"Hello OS"

### `kernel/uart.c`
UART 16550串口驱动，实现字符和字符串输出

### `kernel/kernel.ld`
链接脚本，定义：
- 程序加载地址（0x80000000）
- 代码段、数据段、BSS段的布局
- 栈空间分配（4KB）

## 常见问题

### Q: 编译时提示找不到 `riscv64-unknown-elf-gcc`
**A**: 请确保已安装RISC-V工具链，并将工具链路径添加到`PATH`环境变量。

### Q: 运行后没有输出
**A**: 
1. 检查UART地址是否正确（QEMU virt平台为0x10000000）
2. 确认栈指针已正确设置
3. 使用GDB调试，在关键位置设置断点

### Q: 如何修改输出内容？
**A**: 编辑 `kernel/main.c` 中的 `uart_puts("Hello OS\n");` 即可。

## 参考资源

- [RISC-V特权级规范](https://riscv.org/technical/specifications/)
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

**作者**: [请填写]  
**日期**: 2025-xx-xx

