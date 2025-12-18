# Task6: 系统调用（System Call）

## 项目简介

`task6` 对应《操作系统实践 A（2025-2026）》中的 **第 8 部分：系统调用**。  
在前面已经完成进程管理、内存管理和陷阱框架的基础上，本任务实现了一个完整的 **内核系统调用子系统**，包括：

- 系统调用分发函数 `syscall()`；
- 参数提取与用户内存访问（`argint/argaddr/argstr/fetchaddr/fetchstr`）；
- 一组基础进程/内存/时间/控制相关系统调用（`fork/exit/wait/getpid/sbrk/sleep/...`）；
- 预留 IPC / 文件系统相关系统调用接口，为后续实验打基础。

通过本任务，可以从 **用户视角（C 库函数）** 和 **内核视角（sys_* 实现）** 两侧理解「应用程序如何与内核交互」的完整路径。

## 功能特性

- **系统调用分发**
  - `syscall()` 从 `trapframe->a7` 读取系统调用号，根据 `syscalls[]` 表分发到对应 `sys_xxx` 函数；
  - 使用 `syscall_names[]` 帮助打印可读的调试日志。

- **参数解析与用户内存访问**
  - `argraw/argint/argaddr/argstr`：从 trapframe 中解析系统调用参数；
  - `fetchaddr/fetchstr`：对用户传入的地址和字符串做基本边界检查。

- **进程相关系统调用**
  - `sys_exit` / `sys_getpid` / `sys_fork` / `sys_wait` / `sys_kill`；
  - `sys_sbrk`：调整用户堆大小；
  - `sys_sleep` / `sys_uptime` / `sys_gettimeofday`（部分为占位实现）。

- **系统控制与 IPC 预留**
  - `sys_shutdown`：通过向 QEMU 特殊设备写入值来关闭模拟机；
  - `sys_pipe` / `sys_mq_*` / `sys_sem_*` / `sys_shm_get`：IPC 接口预留（后续实验使用）。

## 目录结构（task6）

```text
task6/
├── kernel/
│   ├── syscall/
│   │   ├── syscall.c      # 系统调用分发与参数解析
│   │   ├── sysproc.c      # 进程/时间/控制相关系统调用
│   │   ├── sysipc.c       # IPC 相关系统调用（实验 8 使用）
│   │   └── sysfile.c      # 文件系统相关 syscall（占位或预留）
│   ├── trap/              # trap 处理，调用 syscall()
│   ├── proc/              # 进程管理（fork/exit/wait 等内核实现）
│   ├── mm/                # 内存管理（sbrk/growproc 需要）
│   └── main.c             # 启动 & 测试菜单
├── user/
│   ├── sys.h              # 用户态 syscall 封装声明
│   ├── ...                # 用户测试程序
├── Makefile               # 构建脚本
├── report.md              # 实验报告（本任务）
└── README.md              # 本说明
```

## 编译与运行

### 编译

```bash
cd task6
make
```

如无异常，会生成 `kernel/kernel` 和 `kernel-qemu` 等文件。

### 运行（QEMU）

```bash
cd task6
make qemu
```

启动后会看到类似输出（省略部分前缀）：

```text
*** RISC-V Operating System ***
System initialized successfully.

=== Interactive Test Menu ===
 1. Run Lab 6 system call tests
 2. Run Lab 7 filesystem tests
 3. Run Lab 8 IPC tests
 4. Run all tests (Lab 6 + 7 + 8)
 0. Exit test harness
Select option>
```

对于本任务，只需要关注 **Lab 6** 的测试：

- 输入 `1` 后回车：运行系统调用相关的所有单元测试；
- 若后续实现了 Lab7/8，对应选项即可直接复用当前框架运行。

要退出测试框架，输入 `0` 即可。

## 关键测试说明（Lab 6）

> 实际的测试代码位于 `kernel/lib/` 或 `user/` 目录，这里只做简要说明，具体请参考 `report.md` 中的「测试与验证」章节。

- **进程相关 syscall 测试**
  - 使用用户程序测试 `fork/exit/wait/getpid` 的基本语义；
  - 验证父子进程 PID 不同、退出状态可被正确回收。

- **内存相关 syscall 测试**
  - 使用 `sbrk` 增加堆空间，向新堆区写入数据再读回；
  - 在错误的情况下（例如超出可用空间）返回 `-1`。

- **时间与控制相关 syscall 测试**
  - 多次调用 `uptime/gettimeofday`，检查数值单调增加；
  - 调用 `shutdown` 验证 QEMU 正常退出。

- **错误处理测试**
  - 构造非法系统调用号，验证内核不会崩溃而是返回 `-1` 并打印日志；
  - 向需要指针参数的 syscall 传入非法地址，验证边界检查是否生效（在当前简化模型下主要检查 `addr < sz`）。

## 调试建议

### 使用 GDB 调试 syscall 流程

```bash
cd task6
make qemu-gdb
```

在另一个终端中：

```bash
riscv64-unknown-elf-gdb kernel-qemu
(gdb) target remote :25000
(gdb) b syscall              # 在 syscall 分发函数处下断点
(gdb) b sys_exit             # 在特定 sys_* 实现处下断点
(gdb) c
```

在断点处，可以查看：

- 当前进程 `myproc()` 的信息（PID、名称、sz 等）；  
- `trapframe` 中 `a0-a7` 的值，确认参数传递是否正确；  
- `syscalls[]` 数组条目，检查是否正确注册。  

### 常见问题排查

- **QEMU 一直在运行，没有明显输出**  
  - 确认已在交互菜单中输入选项 `1` 并回车；  
  - 检查串口输出是否被宿主机终端截断。

- **执行某个 syscall 后系统崩溃**  
  - 在 `syscall()` 和对应 `sys_xxx` 上下断点，单步跟踪；  
  - 检查是否对用户指针直接解引用导致访问非法地址。  

- **新增 syscall 后编译失败或调用无效**  
  - 检查 `sysnum.h` 是否正确添加 `SYS_xxx`；  
  - 检查 `syscall.c` 中 `syscalls[]` 和 `syscall_names[]` 是否更新；  
  - 检查用户态 `sys.h` / stub 是否传递了正确的 syscall 号到 `a7`。  

## 与其它 Lab 的关系

- **依赖 Lab 5：进程管理与调度**  
  - `fork/exit/wait` 等 syscall 直接调用 Lab5 中的进程管理函数；  
  - 系统调用本质上是「受控地调用内核服务」，这些服务大部分由 Lab5/Lab3 实现。  

- **为 Lab 7/8 打基础**  
  - Lab7 文件系统 syscall（`read/write/open/close` 等）会填补 `sys_not_implemented` 的空位；  
  - Lab8 IPC syscall（pipe/消息队列/信号量/共享内存）在此实验中已经完成号位和分发表预留。  

## 参考文档

- 《操作系统实践 A（2025-2026）》第 8 部分：系统调用  
- xv6-riscv 源码与手册中的系统调用章节  
- RISC-V 特权级规范中关于 `ecall`、`scause` 和 `sstatus` 的描述  

---

更详细的设计思路、源码分析和测试结果，请参见同目录下的 `report.md`。  


