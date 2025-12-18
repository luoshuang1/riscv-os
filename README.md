# Task4: 中断处理与时钟管理

## 项目简介

这是操作系统内核实验的第四个任务，实现了完整的中断处理框架和时钟管理机制。系统支持M-mode时钟中断处理、S-mode中断处理、外设中断处理（基于PLIC）、异常处理等功能，并提供了完整的中断测试框架。

## 功能特性

- ✅ M-mode时钟中断处理（timer_vector）
- ✅ S-mode中断处理框架（kernel_vector）
- ✅ 时钟中断处理（timer_interrupt_handler）
- ✅ 外设中断处理（基于PLIC，支持UART）
- ✅ 异常处理机制（非法指令、内存访问、地址未对齐等）
- ✅ 完整的中断测试框架
- ✅ 中断寄存器调试功能
- ✅ 中断开销测量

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
cd task4
make build
```

编译成功后，会生成以下文件：
- `kernel-qemu` - ELF格式的可执行文件
- `kernel/*.o` - 目标文件

### 运行

```bash
make qemu
```

**预期输出**：
```
=== Lab4 test ===
Initializing system...

Physical memory initialized
Kernel virtual memory initialized
About to initialize hart VM...
Kernel VM enabled for hart 0
CPU structures initialized
Trap system initialized
Interrupts enabled

System initialization complete.

========================================
  Starting Interrupt Functionality Tests
========================================

=== Interrupt Register Debug Info ===
1. Basic Register Settings:
   stvec (trap vector) = 0x80001234 ✓ (aligned)
   sie (interrupt enable) = 0x222
     STIE (timer) = 1
     SSIE (software) = 1
     SEIE (external) = 1
   sstatus = 0x200
     SIE (global interrupt enable) = 1

=== Timer Interrupt Test ===
Starting timer interrupt test...
  Interrupt #1 detected! (time: 13345678, ticks: 1)
  Interrupt #2 detected! (time: 14345678, ticks: 2)
  ...

=== Exception Handling Test ===
Test 4: Illegal instruction exception
  ✓ Exception caught successfully!
    Exception type: Illegal instruction
    sepc = 0x80001234
    stval = 0x00000000

=== Interrupt Overhead Test ===
  Processed 10 interrupts
  Average cycles per interrupt: 1000000

========================================
  ALL TESTS COMPLETED
========================================
```

### 清理

```bash
make clean
```

## 目录结构

```
task4/
├── kernel/
│   ├── boot/
│   │   ├── entry.S      # 启动入口（M-mode）
│   │   ├── start.c      # M-mode初始化
│   │   └── main.c       # S-mode主函数
│   ├── trap/
│   │   ├── trap.S       # 中断向量（M-mode和S-mode）
│   │   ├── trap_kernel.c # S-mode中断处理
│   │   └── trap_user.c  # U-mode中断处理（未实现）
│   ├── dev/
│   │   ├── timer.c      # 时钟管理
│   │   ├── uart.c       # UART驱动（支持中断）
│   │   └── plic.c       # PLIC中断控制器
│   ├── lib/
│   │   ├── test_interrupt.c # 中断测试框架
│   │   └── ...
│   └── ...
├── include/
│   ├── trap/trap.h      # 中断处理接口
│   ├── dev/timer.h      # 时钟接口
│   └── ...
├── Makefile             # 构建脚本
├── README.md            # 本文件
└── report.md            # 实验报告
```

## 系统架构

```
[M-mode] timer_vector -> [S-mode] kernel_vector -> [C处理函数] trap_kernel_handler
```

**中断处理流程**：

1. **M-mode时钟中断**（CLINT触发）
   - `timer_vector`处理
   - 更新`CLINT_MTIMECMP`
   - 设置`SIP_SSIP`位（触发S-mode软件中断）

2. **S-mode中断处理**（硬件自动切换）
   - `kernel_vector`保存上下文
   - 调用`trap_kernel_handler()`

3. **中断分发**（C语言处理）
   - 检查`scause`判断中断/异常类型
   - 调用对应处理函数

4. **恢复上下文**
   - 恢复所有寄存器
   - 执行`sret`返回

## 核心接口

### 中断处理

```c
void trap_kernel_init();        // 初始化中断系统
void trap_kernel_inithart();    // 初始化当前CPU的中断处理
void trap_kernel_handler();     // S-mode中断/异常处理核心函数
```

### 时钟管理

```c
void timer_init();              // M-mode时钟初始化
void timer_create();            // 创建系统时钟
void timer_update();            // 更新时钟（ticks++）
uint64 timer_get_ticks();      // 获取系统时钟ticks
```

### 外设中断（PLIC）

```c
void plic_init();               // PLIC初始化
void plic_inithart();           // PLIC核心初始化
int plic_claim(void);           // 获取中断号
void plic_complete(int irq);    // 完成中断处理
```

### 测试接口

```c
void test_run_all(void);        // 运行所有测试
void test_timer_interrupt(void); // 时钟中断测试
void test_exception_handling(void); // 异常处理测试
void test_interrupt_overhead(void); // 中断开销测试
void test_debug_interrupt_registers(void); // 寄存器调试
```

## RISC-V中断机制

### 三级特权级

- **M-mode（Machine）**：最高权限，负责系统启动、硬件故障处理
- **S-mode（Supervisor）**：运行操作系统内核
- **U-mode（User）**：运行普通应用程序

### 核心寄存器

| 寄存器 | 说明 |
|--------|------|
| `mie/sie` | M/S模式中断使能寄存器 |
| `mip/sip` | M/S模式中断挂起寄存器 |
| `mtvec/stvec` | M/S模式中断/异常入口地址 |
| `mcause/scause` | M/S模式中断/异常原因码 |
| `medeleg/mideleg` | M模式委托给S模式的中断/异常类型 |

### 中断委托机制

- M-mode可以将部分中断/异常委托给S-mode处理
- 使用`medeleg`（异常委托）和`mideleg`（中断委托）寄存器
- 时钟中断：M-mode处理硬件部分，然后委托给S-mode

## 测试用例

### 时钟中断测试

```c
test_timer_interrupt();
// 等待5次时钟中断，验证中断正常触发和处理
```

### 异常处理测试

```c
test_exception_handling();
// 测试非法指令、内存访问、地址未对齐等异常
```

### 中断开销测试

```c
test_interrupt_overhead();
// 测量中断处理的时间开销
```

### 寄存器调试

```c
test_debug_interrupt_registers();
// 检查所有中断寄存器的设置
```

## 调试方法

### 使用GDB调试

**终端1** - 启动QEMU并等待调试器连接：
```bash
make qemu-gdb
```

**终端2** - 启动GDB：
```bash
riscv64-unknown-elf-gdb kernel-qemu
(gdb) target remote :25000
(gdb) b kernel_vector      # 在中断向量设置断点
(gdb) b trap_kernel_handler # 在中断处理函数设置断点
(gdb) c                    # 继续执行
(gdb) layout asm           # 显示汇编代码
(gdb) print/x $scause      # 打印scause寄存器
```

### 中断寄存器检查

使用`test_debug_interrupt_registers()`函数检查：
- `stvec`：中断向量地址
- `sie`：中断使能位
- `sstatus`：全局中断使能
- `sip`：中断挂起位

## 常见问题

### Q: 中断无响应
**A**: 
1. 检查中断使能位（`sie`、`sstatus.SIE`）
2. 检查中断向量地址（`stvec`）是否设置且对齐
3. 检查中断委托（`mideleg`）是否配置
4. 使用`test_debug_interrupt_registers()`检查所有寄存器

### Q: 中断处理中系统崩溃
**A**: 
1. 检查栈指针是否正确设置
2. 检查寄存器保存顺序（sp必须先保存）
3. 检查栈对齐（必须16字节对齐）
4. 使用GDB调试，在`kernel_vector`设置断点

### Q: 时钟中断频率异常
**A**: 
1. 检查`INTERVAL`常量设置
2. 检查`CLINT_MTIMECMP`更新逻辑
3. 检查`SIP_SSIP`位是否及时清除
4. 使用`timer_get_ticks()`验证中断频率

### Q: 异常处理后程序无法继续
**A**: 
1. 检查`sepc`是否正确更新（跳过异常指令）
2. 检查异常处理模式是否正确设置
3. 检查异常类型是否支持恢复

## 技术要点

### M-mode时钟中断

- 使用`CLINT_MTIMECMP`与`CLINT_MTIME`比较触发中断
- 必须更新`MTIMECMP`为未来时间，否则会立即再次触发
- 使用`mscratch`寄存器存储临时数据（不能使用栈）

### S-mode中断处理

- 保存所有32个通用寄存器到栈
- 栈必须16字节对齐
- 使用`scause`寄存器判断中断/异常类型

### 中断委托

- M-mode时钟中断通过设置`SIP_SSIP`位委托给S-mode
- S-mode的`trap_kernel_handler`检查`scause == 1`处理时钟中断

### 外设中断（PLIC）

- 使用`plic_claim()`获取中断号
- 必须使用`plic_complete()`完成中断处理
- 支持中断优先级设置

## 参考资源

- [RISC-V特权级规范](https://riscv.org/technical/specifications/)
- [SBI Timer Extension](https://github.com/riscv-non-isa/riscv-sbi-doc)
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

