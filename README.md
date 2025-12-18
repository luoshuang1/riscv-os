# Task5: 进程管理与调度

## 项目简介

这是操作系统内核实验的第五个任务，实现了完整的进程管理和调度机制。系统支持进程创建、退出、等待、上下文切换、轮转调度等功能，并提供了完整的进程测试框架。

## 功能特性

- ✅ 进程结构体（proc_t）和进程状态管理
- ✅ 进程创建（create_process）
- ✅ 进程退出（proc_exit）
- ✅ 进程等待（wait_process）
- ✅ 上下文切换（swtch）
- ✅ 轮转调度器（scheduler）
- ✅ 第一个用户进程创建（proc_make_first）
- ✅ 进程测试框架
- ✅ 进程同步测试（生产者-消费者）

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
cd task5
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
=== WHU OS Lab: Process Tests ===
Initializing system...

Physical memory initialized
Kernel virtual memory initialized
About to initialize hart VM...
Kernel VM enabled for hart 0
CPU structures initialized
Trap system initialized

System initialization complete.
Creating test runner...

=== Process Creation Test ===
Created pid=1
Created 63 additional processes
[simple_task] pid=1 running
[simple_task] pid=1 exiting
...

=== Scheduler Test ===
[cpu_intensive] pid=1 done
[cpu_intensive] pid=2 done
[cpu_intensive] pid=3 done
Scheduler test finished, cycles=12345678

=== Synchronization Test ===
[producer] produced, buffer=1
[consumer] consumed, buffer=0
...
Synchronization test completed

All tests done.
```

### 清理

```bash
make clean
```

## 目录结构

```
task5/
├── kernel/
│   ├── proc/
│   │   ├── proc.c        # 进程管理（创建、退出、等待）
│   │   ├── swtch.S       # 上下文切换
│   │   └── cpu.c         # CPU结构管理
│   ├── trap/
│   │   ├── trap_user.c  # 用户态trap处理
│   │   └── ...
│   ├── lib/
│   │   ├── test_proc.c  # 进程测试框架
│   │   └── ...
│   └── ...
├── include/
│   ├── proc/
│   │   ├── proc.h       # 进程结构体定义
│   │   └── cpu.h        # CPU结构体定义
│   └── ...
├── Makefile             # 构建脚本
├── README.md            # 本文件
└── report.md            # 实验报告
```

## 系统架构

```
[进程表] -> [调度器] -> [上下文切换] -> [进程执行]
```

**进程生命周期**：

```
UNUSED → RUNNABLE → RUNNING → (yield) → RUNNABLE
                                    ↓
                                 proc_exit()
                                    ↓
                                 ZOMBIE → (wait) → UNUSED
```

**调度流程**：

1. **调度器**遍历进程表，查找RUNNABLE进程
2. **设置状态**为RUNNING，调用swtch切换上下文
3. **进程执行**，可以调用yield()主动让出CPU
4. **进程退出**时设置状态为ZOMBIE，切换回调度器
5. **父进程**调用wait_process回收子进程资源

## 核心接口

### 进程管理

```c
void proc_init(void);                    // 初始化进程子系统
int create_process(void (*entry)(void)); // 创建新进程
void proc_exit(int status);              // 退出当前进程
int wait_process(int *status);           // 等待子进程退出
void yield(void);                        // 主动让出CPU
void scheduler(void);                    // 调度器（不返回）
```

### 上下文切换

```c
void swtch(context_t *old, context_t *new);  // 上下文切换
```

### 进程查询

```c
proc_t* myproc(void);     // 获取当前进程
cpu_t* mycpu(void);        // 获取当前CPU
int mycpuid(void);         // 获取当前CPU ID
```

### 测试接口

```c
void run_proc_tests(void);              // 运行所有测试
void test_process_creation(void);      // 进程创建测试
void test_scheduler(void);              // 调度器测试
void test_synchronization(void);        // 同步测试
void debug_proc_table(void);            // 打印进程表
```

## 进程状态

| 状态 | 说明 | 典型场景 |
|------|------|----------|
| `PROC_STATE_UNUSED` | 空闲，可分配 | 系统启动时的空槽位 |
| `PROC_STATE_RUNNABLE` | 可被调度运行 | fork后的子进程 |
| `PROC_STATE_RUNNING` | 正在CPU上执行 | 被调度器选中 |
| `PROC_STATE_SLEEPING` | 等待事件或资源 | 调用sleep（未实现） |
| `PROC_STATE_ZOMBIE` | 已退出，待父进程回收 | exit()之后 |

## 进程结构体

```c
typedef struct proc {
    int pid;                 // 进程ID
    int state;               // 进程状态
    int exit_state;          // 退出状态
    
    struct proc* parent;     // 父进程指针
    
    pgtbl_t pgtbl;           // 用户态页表
    uint64 heap_top;         // 用户堆顶
    uint64 ustack_pages;     // 用户栈页数
    trapframe_t* tf;         // 陷阱帧
    
    uint64 kstack;           // 内核栈虚拟地址
    context_t ctx;           // 内核态上下文
    
    struct mmap_region* mmap; // mmap区域链表
} proc_t;
```

## 上下文切换

上下文切换（swtch）保存和恢复以下寄存器：

- `ra`: 返回地址
- `sp`: 栈指针
- `s0-s11`: callee-saved寄存器

**为什么只保存这些寄存器？**

- **调用者保存寄存器**（t0-t6, a0-a7）：由调用者保存，函数可以自由使用
- **被调用者保存寄存器**（s0-s11, sp, ra）：必须保存，否则会破坏调用者状态

## 调度算法

当前实现使用**轮转调度（Round-Robin）**：

1. 按顺序遍历进程表
2. 查找第一个RUNNABLE进程
3. 设置状态为RUNNING，切换上下文
4. 进程执行后，切换回调度器
5. 继续查找下一个RUNNABLE进程

**特点**：
- 简单实现，开销低
- 所有进程公平获得CPU时间
- 避免饥饿问题

## 测试用例

### 进程创建测试

```c
test_process_creation();
// 测试进程创建、进程表限制、进程执行和退出
```

### 调度器测试

```c
test_scheduler();
// 测试多个进程并发执行，验证调度器正确调度
```

### 同步测试

```c
test_synchronization();
// 测试生产者-消费者问题，验证进程同步机制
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
(gdb) b scheduler        # 在调度器设置断点
(gdb) b swtch            # 在上下文切换设置断点
(gdb) b create_process   # 在进程创建设置断点
(gdb) c                  # 继续执行
(gdb) print procs[0]     # 打印进程信息
```

### 进程表调试

使用`debug_proc_table()`函数打印所有进程状态：
```c
debug_proc_table();
// 输出：
// PID:1 State:1 Parent:0
// PID:2 State:1 Parent:1
// ...
```

## 常见问题

### Q: 进程创建失败
**A**: 
1. 检查进程表是否已满（NPROC限制）
2. 检查内存是否足够分配内核栈
3. 使用`debug_proc_table()`查看进程表状态

### Q: 上下文切换后系统崩溃
**A**: 
1. 检查上下文是否正确初始化（ra和sp）
2. 检查栈指针是否16字节对齐
3. 使用GDB调试，在swtch设置断点

### Q: 调度器无法找到可运行进程
**A**: 
1. 检查进程状态：使用`debug_proc_table()`查看
2. 检查进程创建：确保进程正确创建并设置为RUNNABLE
3. 检查状态转换：确保yield和proc_exit正确设置状态

### Q: 进程退出后资源未释放
**A**: 
1. 确保父进程调用`wait_process()`回收子进程
2. 检查`free_kstack()`是否正确释放内核栈
3. 检查进程表是否重置为UNUSED状态

## 技术要点

### 进程创建

- 从进程表中查找UNUSED槽位
- 分配内核栈并初始化上下文
- 设置进程状态为RUNNABLE

### 上下文切换

- 保存当前进程的callee-saved寄存器
- 恢复目标进程的callee-saved寄存器
- 通过ra寄存器跳转到目标进程

### 调度器

- 轮转调度：按顺序遍历进程表
- 只调度RUNNABLE状态的进程
- 使用swtch切换上下文

### 进程退出

- 设置状态为ZOMBIE，保存退出状态
- 切换回调度器
- 父进程调用wait_process回收资源

## 参考资源

- [xv6-riscv源码](https://github.com/mit-pdos/xv6-riscv)
- [xv6手册](https://pdos.csail.mit.edu/6.828/2025/xv6/book-riscv-rev5.pdf)
- [RISC-V调用约定](https://riscv.org/wp-content/uploads/2015/01/riscv-calling.pdf)
- 《操作系统概念》第3-5章：进程、线程、CPU调度

## 实验报告

详细的实验报告请查看 [report.md](./report.md)，包含：
- 技术设计说明
- 关键代码实现
- 测试验证结果
- 问题与总结
- 思考题回答

---

仓库 https://gitee.com/luoshuang148/riscv-os.git

