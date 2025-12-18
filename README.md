# Task3: 页表与内存管理

## 项目简介

这是操作系统内核实验的第三个任务，实现了完整的物理内存分配器和页表管理系统，并成功启用虚拟内存。系统支持RISC-V Sv39三级页表机制，实现了内核页表初始化、虚拟内存激活、内存统计等功能。

## 功能特性

- ✅ 物理内存分配器（空闲页链表管理）
- ✅ 页表管理系统（三级页表遍历、映射、销毁）
- ✅ 内核页表初始化（代码段、数据段、设备映射）
- ✅ 虚拟内存激活（SATP寄存器设置、TLB刷新）
- ✅ 页表调试功能（dump_pagetable）
- ✅ 内存统计功能（pmm_stats）
- ✅ RISC-V Sv39页表机制支持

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
cd task3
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
=== RISC-V OS with Virtual Memory ===
Virtual memory enabled!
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
  '8' - Show memory statistics
  '9' - Dump kernel page table
  'a' - Test physical memory allocator
  'b' - Test pagetable functions
  'c' - Test virtual memory activation
  'h' - Show this help
  'q' - Quit
==========================

> 
```

**交互式测试**：
- 按 `8` - 显示内存统计信息
- 按 `9` - 打印内核页表内容
- 按 `a` - 测试物理内存分配器
- 按 `b` - 测试页表功能
- 按 `c` - 测试虚拟内存激活
- 按 `q` - 退出程序

### 清理

```bash
make clean
```

## 目录结构

```
task3/
├── kernel/
│   ├── entry.S      # 启动汇编代码（初始化内存管理和虚拟内存）
│   ├── main.c       # C语言主函数（交互式测试）
│   ├── uart.c       # UART串口驱动
│   ├── console.c    # 控制台层
│   ├── printf.c     # printf格式化输出
│   ├── pmm.c        # 物理内存管理器
│   ├── pmm.h        # 物理内存管理器头文件
│   ├── vmm.c        # 虚拟内存管理器（页表管理）
│   ├── vmm.h        # 虚拟内存管理器头文件
│   ├── vm.c         # 内核虚拟内存初始化
│   ├── riscv.h      # RISC-V相关定义
│   └── kernel.ld    # 链接脚本
├── Makefile         # 构建脚本
├── README.md        # 本文件
└── report.md        # 实验报告
```

## 系统架构

```
[物理内存管理器] pmm.c -> [虚拟内存管理器] vmm.c -> [内核虚拟内存] vm.c
```

**核心模块**：

1. **物理内存管理器** (`pmm.c`):
   - `pmm_init()` - 初始化物理内存管理器
   - `alloc_page()` - 分配一个物理页
   - `free_page()` - 释放一个物理页
   - `pmm_stats()` - 显示内存统计信息

2. **虚拟内存管理器** (`vmm.c`):
   - `create_pagetable()` - 创建新页表
   - `map_page()` - 映射单个页面
   - `map_region()` - 映射一个区域
   - `walk_lookup()` - 查找页表项
   - `destroy_pagetable()` - 销毁页表
   - `dump_pagetable()` - 打印页表内容

3. **内核虚拟内存** (`vm.c`):
   - `kvminit()` - 初始化内核页表
   - `kvminithart()` - 激活虚拟内存

## RISC-V Sv39页表机制

### 虚拟地址格式

39位虚拟地址分为4部分：
- **最高25位**：保留（0）
- **VPN[2]**：第38-30位（9位）- Level 2页表索引
- **VPN[1]**：第29-21位（9位）- Level 1页表索引
- **VPN[0]**：第20-12位（9位）- Level 0页表索引
- **页内偏移**：第11-0位（12位）

### 页表项（PTE）格式

- **V位**（bit 0）：有效性标志
- **R/W/X位**（bits 1-3）：读/写/执行权限
- **U位**（bit 4）：用户态访问权限
- **PPN**（bits 53:10）：物理页号（44位）

### 三级页表结构

- **根页表**（Level 2）：存储VPN[2]对应的二级页表地址
- **二级页表**（Level 1）：存储VPN[1]对应的一级页表地址
- **一级页表**（Level 0）：存储VPN[0]对应的物理页号（PPN）

## 核心接口

### 物理内存管理

```c
void pmm_init(void);                    // 初始化物理内存管理器
void* alloc_page(void);                 // 分配一个物理页（4KB）
void free_page(void* page);             // 释放一个物理页
void* alloc_pages(int n);               // 分配连续的n个页面
void pmm_stats(void);                   // 显示内存统计信息
```

### 虚拟内存管理

```c
pagetable_t create_pagetable(void);     // 创建新页表
void destroy_pagetable(pagetable_t pt); // 销毁页表
int map_page(pagetable_t pt, uint64 va, uint64 pa, int perm);  // 映射单个页面
int map_region(pagetable_t pt, uint64 va, uint64 pa, uint64 size, int perm);  // 映射区域
pte_t* walk_lookup(pagetable_t pt, uint64 va);  // 查找页表项
void dump_pagetable(pagetable_t pt, int level);  // 打印页表内容
```

### 内核虚拟内存

```c
void kvminit(void);      // 初始化内核页表
void kvminithart(void);  // 激活虚拟内存
```

## 测试用例

### 物理内存分配器测试

```c
// 测试基本分配和释放
void *page1 = alloc_page();
void *page2 = alloc_page();
assert(page1 != page2);
assert(((uint64)page1 & 0xFFF) == 0);  // 页对齐检查

// 测试数据写入
*(int*)page1 = 0x12345678;
assert(*(int*)page1 == 0x12345678);

// 测试释放和重新分配
free_page(page1);
void *page3 = alloc_page();
assert(page3 == page1);  // 应该重用page1的地址
```

### 页表功能测试

```c
// 创建页表
pagetable_t pt = create_pagetable();

// 分配物理页并映射
uint64 va = 0x1000000;
uint64 pa = (uint64)alloc_page();
map_page(pt, va, pa, PTE_R | PTE_W);

// 查找页表项
pte_t *pte = walk_lookup(pt, va);
assert(pte != 0 && (*pte & PTE_V));
assert(PTE_PPN(*pte) == pa);

// 销毁页表
destroy_pagetable(pt);
```

### 虚拟内存激活测试

```c
// 检查虚拟内存是否启用
uint64 satp = r_satp();
assert(satp != 0);

// 测试内核代码访问
void (*func)(void) = test_function;
assert((uint64)func >= KERNBASE);

// 测试设备访问
volatile unsigned char *uart = (volatile unsigned char *)UART0;
unsigned char lsr = uart[5];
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
(gdb) b kvminit          # 在内核页表初始化处设置断点
(gdb) b walk             # 在页表遍历函数设置断点
(gdb) c                  # 继续执行
(gdb) layout src         # 显示源代码
(gdb) print *pte         # 打印页表项内容
```

### 查看内存布局

```bash
make check-layout
```

### 查看页表内容

在交互式程序中按 `9` 键，或调用：
```c
dump_pagetable(kernel_pagetable, 2);
```

### 查看内存统计

在交互式程序中按 `8` 键，或调用：
```c
pmm_stats();
```

## 常见问题

### Q: 启用分页后系统崩溃
**A**: 
1. 检查内核代码段是否已映射（`kvminit()`中）
2. 检查栈空间是否已映射
3. 检查设备地址是否已映射
4. 使用`dump_pagetable()`检查页表内容

### Q: 页表映射失败
**A**: 
1. 检查地址是否页对齐（4KB边界）
2. 检查内存是否充足（使用`pmm_stats()`）
3. 检查是否重复映射（已映射的页面不能再次映射）

### Q: 内存泄漏
**A**: 
1. 使用`pmm_stats()`定期检查内存使用
2. 确保所有分配的页表页都被正确释放
3. 使用`destroy_pagetable()`销毁页表时确保释放所有页表页

### Q: 地址转换错误
**A**: 
1. 检查VPN提取算法是否正确
2. 检查PTE格式是否正确
3. 检查物理地址计算是否正确
4. 使用`dump_pagetable()`检查页表内容

## 技术要点

### 物理内存分配

- 使用空闲页链表管理可用内存
- 每个空闲页的前8字节存储指向下一个空闲页的指针
- 分配和释放都是O(1)时间复杂度
- 分配时清零页面，防止信息泄漏

### 页表管理

- 三级页表结构（Sv39）
- 按需分配页表页
- 支持R/W/X/U权限位
- 支持区域映射（多个连续页面）

### 虚拟内存激活

- 设置SATP寄存器指向根页表
- 执行`sfence.vma`刷新TLB
- 采用恒等映射（虚拟地址=物理地址）简化实现

## 参考资源

- [RISC-V特权级规范](https://riscv.org/technical/specifications/)
- [RISC-V Sv39页表机制](https://riscv.org/wp-content/uploads/2017/05/riscv-privileged-v1.10.pdf)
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

