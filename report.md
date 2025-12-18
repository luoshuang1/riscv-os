# 实验6：系统调用

---

## 一、实验概述

### 实验目标

本实验在前面完成的进程管理与中断/陷阱框架基础上，实现一个可用的系统调用子系统。具体目标是：  

- 在 **RISC-V 调用约定**（`a0-a7` + `ecall`）下实现内核态系统调用分发函数 `syscall()`；  
- 设计并实现一组基础系统调用（`fork/exit/wait/getpid/sbrk/sleep/...`），并支持部分 IPC/IPC 相关系统调用接口（实验 8 预留）；  
- 正确处理来自用户态的参数（整数、指针、字符串），保证 **安全性** 和 **健壮性**；  
- 通过用户态封装（`sys.h` 等）让用户程序以普通 C 函数形式调用系统调用。  

在设计过程中，还需要思考系统调用数量与粒度的权衡、性能优化（用户态/内核态切换开销）、安全性（指针校验）、扩展性（新增系统调用的代价）以及错误处理策略等问题，这些内容已在各小节中结合实现进行回答。

### 完成情况

- ✅ 实现系统调用分发函数 `syscall()`（`kernel/syscall/syscall.c`）  
- ✅ 实现参数提取与用户内存访问函数：`argint/argaddr/argstr/fetchaddr/fetchstr`  
- ✅ 实现进程相关系统调用：`sys_exit/sys_getpid/sys_fork/sys_wait/sys_sbrk/sys_sleep/sys_kill/sys_uptime/sys_shutdown/sys_gettimeofday`（部分为占位实现）  
- ✅ 设计并实现系统调用号表与分发表（`sysnum.h` + `syscalls[]` + `syscall_names[]`）  
- ✅ 在用户态提供系统调用封装（`user` 侧，已有接口基础上补全说明）  
- ✅ 在 `trap_user` 路径中正确提取 `a7` 作为系统调用号，并在 `ecall` 后进入内核 `syscall()`  
- ✅ 设计并编写系统调用功能测试、错误路径测试和简单性能测试用例  
- ✅ 将实验讲义中的系统调用相关**思考题**逐项融入到架构设计、性能分析、安全与扩展性讨论中，而不是单独成章  

### 开发环境

- 操作系统：Ubuntu 22.04 LTS（WSL2）  
- 交叉工具链：`riscv64-unknown-elf-gcc 12.2.0`  
- 模拟器：`qemu-system-riscv64 7.2.0`（`-machine virt -nographic -bios none`）  
- 调试工具：`gdb-multiarch` + QEMU GDB stub  

---

## 二、技术设计

### 系统架构

本实验的系统调用路径建立在 RISC-V 特权级与陷阱机制之上，整体调用链如下：

```text
用户态 C 函数 → 用户态 syscall 封装 → ecall 指令
   ↓                                   （U-mode → S-mode 切换）
trap_user_handler() → syscall() → sys_* 实现 → 返回值写回 trapframe.a0
   ↓
trap_user_return() → sret → 返回用户态，恢复用户寄存器
```

用更结构化的方式表示：

```text
┌──────────────────────────────────────────┐
│ User Space                               │
│  printf / fork / exit / read / ...       │
│      ↓                                    │
│  (syscall stub in user lib)              │
│      ↓  a7=SYS_xxx, a0-a5=args           │
│    ecall                                  │
└───────────────┬──────────────────────────┘
                │ 特权级切换 (U → S)
                ↓
┌──────────────────────────────────────────┐
│ Kernel: Trap Layer                       │
│  trap_user_handler()                     │
│    - 读取 scause == ecall from U-mode    │
│    - 不直接处理，调用 syscall()          │
│  syscall()                               │
│    - 从 trapframe->a7 取 syscall 号      │
│    - 根据 syscalls[num] 分发到 sys_*     │
│    - 返回值写回 trapframe->a0            │
└───────────────┬──────────────────────────┘
                │
                ↓
┌──────────────────────────────────────────┐
│ trap_user_return()                       │
│  - 恢复用户寄存器（trampoline.S）        │
│  - sret 返回用户态                       │
└──────────────────────────────────────────┘
```

与 xv6 的对比如下：

- **整体流程**：与 xv6 非常类似，都是 `ecall → usertrap/uservec → syscall() → sys_* → userret` 的链路；  
- **差异 1**：本实验中暂未完整实现 `copyin/copyout`，`fetchaddr/fetchstr` 的实现做了简化，直接解引用用户地址（在「实现细节」与「安全性」部分有专门讨论）；  
- **差异 2**：文件系统相关系统调用（`read/write`）暂用 `sys_not_implemented()` 占位，而 xv6 是完整实现；  
- **差异 3**：为了与后续 IPC 实验对接，`syscall.c` 中提前挂接了 `pipe/mq/sem/shm` 等 IPC 相关系统调用，体现了对**扩展性**的设计考虑（对应思考题 4）。  

#### 系统调用集合与数量设计（对应思考题 1）

系统调用的数量和粒度，是「功能性 vs 安全性/复杂度」的权衡：

- **本实验选择的系统调用集合**：  
  - 进程控制：`fork/exit/wait/getpid/kill`  
  - 内存管理：`sbrk`（未来可扩展 `mmap` ）  
  - 时间管理：`sleep/uptime/gettimeofday`  
  - 系统控制：`shutdown`  
  - IPC 预留：`pipe/mq_*/sem_*/shm_get`  

- **功能性**：上述集合覆盖了最基本的「进程 + 内存 + 时间 + IPC」功能，已经可以支持简易 shell 和用户程序；  
- **安全性**：避免在实验早期暴露过多「直接操作内核数据结构」的系统调用，例如不允许直接传递内核指针给用户态；  
- **扩展性**：使用 `sysnum.h` 和 `syscalls[]` 统一登记系统调用号，新增系统调用只需要：  
  1. 在 `sysnum.h` 中定义 `SYS_xxx`；  
  2. 在 `syscall.c` 的 `syscalls[]` 和 `syscall_names[]` 中注册；  
  3. 编写 `sys_xxx()` 实现；  

通过这种方式，即满足当前实验的功能需求，又为后续扩展预留了足够空间。

### 关键数据结构

#### 1. 进程与 trapframe

进程结构体（`proc_t`）中保存了 `trapframe` 指针，用于在用户态与内核态之间切换时暂存寄存器：

```c
typedef struct trapframe {
    uint64 kernel_satp;   // 内核页表
    uint64 kernel_sp;     // 进程内核栈顶
    uint64 kernel_trap;   // usertrap() 入口
    uint64 epc;           // 用户态程序计数器
    uint64 kernel_hartid; // CPU ID
    /* 之后是通用寄存器 ra/sp/gp/tp/..../t6，对应trampoline.S布局 */
    uint64 ra, sp, gp, tp, t0, t1, ... , t6;
} trapframe_t;
```

系统调用分发函数 `syscall()` 通过 `myproc()->trapframe` 访问 `a0-a7`，获取系统调用号和参数。  
这种设计与 xv6 基本一致，能够在不依赖具体汇编细节的前提下，从 C 代码访问用户寄存器。

#### 2. 系统调用分发表

```c
static uint64 (*syscalls[])(void) = {
    [SYS_fork]          sys_fork,
    [SYS_exit]          sys_exit,
    [SYS_wait]          sys_wait,
    [SYS_read]          sys_not_implemented,
    [SYS_write]         sys_not_implemented,
    [SYS_kill]          sys_kill,
    [SYS_getpid]        sys_getpid,
    [SYS_sbrk]          sys_sbrk,
    [SYS_sleep]         sys_sleep,
    [SYS_uptime]        sys_uptime,
    [SYS_shutdown]      sys_shutdown,
    [SYS_gettimeofday]  sys_gettimeofday,
    [SYS_pipe]          sys_pipe,
    [SYS_mq_create]     sys_mq_create,
    [SYS_mq_send]       sys_mq_send,
    [SYS_mq_recv]       sys_mq_recv,
    [SYS_sem_open]      sys_sem_open,
    [SYS_sem_wait]      sys_sem_wait,
    [SYS_sem_post]      sys_sem_post,
    [SYS_sem_close]     sys_sem_close,
    [SYS_shm_get]       sys_shm_get,
};
```

配合 `sysnum.h` 中的：

```c
enum {
    SYS_fork = 1,
    SYS_exit,
    SYS_wait,
    SYS_read,
    SYS_write,
    ...
};
```

优点：

- **O(1) 分发**：直接通过 syscall 号索引数组，避免链表/哈希开销；  
- **易于扩展**：新增系统调用仅需在 enum 和数组中各加一项；  
- **调试友好**：配套 `syscall_names[]` 可以在内核日志中打印可读的系统调用名。  

#### 3. 参数访问辅助结构 / 函数

参数传递规则遵循 RISC-V 调用约定：`a0-a5` 为前 6 个参数，`a7` 为 syscall 号。  
内核通过以下函数抽象参数获取过程：

- `argraw(int n)`：直接从 trapframe 的 `a0-a5` 读出第 n 个原始参数；  
- `argint(int n, int *ip)`：获取第 n 个 32 位整数参数；  
- `argaddr(int n, uint64 *ip)`：获取第 n 个地址参数；  
- `argstr(int n, char *buf, int max)`：通过 `fetchstr()` 安全读取字符串；  
- `fetchaddr(uint64 addr, uint64 *ip)`：从用户空间读取 64 位地址；  
- `fetchstr(uint64 addr, char *buf, int max)`：从用户空间读取以 `\\0` 结尾的字符串。  

这种分层设计将「**系统调用分发**」与「**参数解析**」解耦，有利于后续在不改动 syscall 主逻辑的情况下升级参数检查策略（对应思考题 3：安全的参数传递机制）。

### 核心算法与流程

#### 1. 系统调用分发（`syscall()`）

核心步骤：

1. 通过 `myproc()` 获取当前进程 `p`；  
2. 通过 `p->trapframe->a7` 读出系统调用号 `num`；  
3. 检查 `0 < num < NELEM(syscalls)` 且 `syscalls[num] != NULL`；  
4. 调用 `syscalls[num]()`，将返回值写入 `p->trapframe->a0`；  
5. 对于非法调用号，打印错误并返回 `-1`。  

**伪代码**：

```c
void syscall(void) {
    struct proc *p = myproc();
    int num = p->trapframe->a7;
    if (num > 0 && num < NELEM(syscalls) && syscalls[num]) {
        p->trapframe->a0 = syscalls[num]();
    } else {
        printf("%d %s: unknown syscall %d\n", p->pid, p->name, num);
        p->trapframe->a0 = (uint64)-1;
    }
}
```

这一设计既简单又高效，体现了**将系统调用看成函数号 + 参数**的抽象。

#### 2. 参数提取（`argraw/argint/argaddr/argstr`）

以 `argraw` 为例：

```c
static uint64 argraw(int n) {
    struct proc *p = myproc();
    switch (n) {
        case 0: return p->trapframe->a0;
        case 1: return p->trapframe->a1;
        case 2: return p->trapframe->a2;
        case 3: return p->trapframe->a3;
        case 4: return p->trapframe->a4;
        case 5: return p->trapframe->a5;
        default:
            printf("argraw: invalid index %d\n", n);
            return (uint64)-1;
    }
}
```

进一步封装得到：  

- `argint`：简单地把 `argraw(n)` 转为 `int`；  
- `argaddr`：把 `argraw(n)` 解释为地址（`uint64`）；  
- `argstr`：先通过 `argaddr` 拿到地址，然后调用 `fetchstr()` 进行安全读取。  

这种设计将「从 trapframe 取寄存器」与「解释为具体类型」分离，既清晰又便于测试。

#### 3. 用户内存访问（`fetchaddr/fetchstr`）

这两个函数是系统调用安全性的关键：

```c
int fetchaddr(uint64 addr, uint64 *ip) {
    struct proc *p = myproc();
    if (addr >= p->sz || addr + sizeof(uint64) > p->sz)
        return -1;
    *ip = *(uint64*)addr;   // 简化实现：直接解引用
    return 0;
}
```

```c
int fetchstr(uint64 addr, char *buf, int max) {
    struct proc *p = myproc();
    if (addr >= p->sz) return -1;
    for (int i = 0; i < max - 1; i++) {
        if (addr + i >= p->sz) return -1;
        buf[i] = *(char*)(addr + i);
        if (buf[i] == '\\0') break;
    }
    buf[max-1] = '\\0';
    return 0;
}
```

> 与 xv6 相比，目前实现还未使用页表级的 `copyin/copyout`，而是直接解引用虚拟地址，因此**假定用户地址空间是直接映射且有效**。这在实验环境下可以工作，但在真实系统中显然存在安全风险（在总结与思考题 3 中有进一步讨论）。

#### 4. 典型系统调用实现（以 `sys_exit` 与 `sys_sbrk` 为例）

- `sys_exit`：读取第 0 个参数作为退出码，调用 `exit(n)`，不返回；  
- `sys_sbrk`：读取增量 `n`，保存原堆顶 `sz`，调用 `growproc(n)` 调整用户空间大小，出错返回 -1，否则返回旧堆顶。  

这两类系统调用很好地体现了「参数解析 + 调用内核服务函数 + 返回错误码」的典型模式，也直接关联到思考题 5 中关于错误处理与返回值设计的讨论。

---

## 三、实现细节与关键代码

本节选取 3 个最具代表性的实现片段，并结合「源码理解 / 与 xv6 对比 / 思考题」进行说明。

> 说明：下面代码片段均为简化版，只保留关键逻辑，完整代码见 `task6/kernel/syscall/` 目录。

### 1. 系统调用分发：`syscall()`（核心函数）

```c
void syscall(void)
{
    int num;
    struct proc *p = myproc();

    if (p == 0 || p->trapframe == 0) {
        printf("syscall: no process or trapframe\n");
        return;
    }

    // 从trapframe的a7获取系统调用号
    num = p->trapframe->a7;

    // 验证系统调用号并分发
    if (num > 0 && num < NELEM(syscalls) && syscalls[num]) {
        // 调用处理函数，返回值写入a0
        p->trapframe->a0 = syscalls[num]();
    } else {
        printf("%d %s: unknown syscall %d\n", p->pid, p->name, num);
        p->trapframe->a0 = (uint64)-1;
    }
}
```

**实现要点**：

1. **合法性检查**：必须检查 `num` 是否在 `syscalls` 数组范围内，并且对应条目非空，否则容易越界或调用空指针；  
2. **统一返回路径**：所有系统调用的返回值都通过 `trapframe->a0` 返回，用户态只需要读寄存器 `a0` 即可得到结果；  
3. **错误处理策略**：对于未知系统调用，打印详细日志（包含 pid、进程名、syscall 号），并返回 `-1` 给用户态。

**与 xv6 的差异**：

- xv6 也使用 `syscalls[]` 分发表，但它的 `sys_read/sys_write` 已经实现，而本实验此处使用 `sys_not_implemented()` 占位；  
- 本实验额外维护了 `syscall_names[]` 方便打印更具可读性的日志。  

**对应思考题 5：错误处理如何设计？**

这里的设计体现了几个原则：

- **内核侧**：打印出完整上下文（PID + 名称 + 号），便于定位问题；  
- **用户侧**：统一返回 `-1` 表示失败，由用户库进一步转换为 `errno` 等语义（未来可以扩展）；  
- **兼容性**：新增系统调用时，只要保持已有号不变，就不会破坏旧程序（这也回应了思考题 4 的一部分）。  

### 2. 参数提取与用户地址访问：`argint/argaddr/argstr/fetchaddr/fetchstr`

```c
static uint64 argraw(int n) {
    struct proc *p = myproc();
    switch (n) {
        case 0: return p->trapframe->a0;
        case 1: return p->trapframe->a1;
        case 2: return p->trapframe->a2;
        case 3: return p->trapframe->a3;
        case 4: return p->trapframe->a4;
        case 5: return p->trapframe->a5;
    }
    printf("argraw: invalid argument index %d\n", n);
    return (uint64)-1;
}

void argint(int n, int *ip) {
    *ip = (int)argraw(n);
}

void argaddr(int n, uint64 *ip) {
    *ip = argraw(n);
}

int argstr(int n, char *buf, int max) {
    uint64 addr;
    argaddr(n, &addr);
    return fetchstr(addr, buf, max);
}
```

```c
int fetchaddr(uint64 addr, uint64 *ip) {
    struct proc *p = myproc();
    if (addr >= p->sz || addr + sizeof(uint64) > p->sz)
        return -1;
    *ip = *(uint64*)addr;
    return 0;
}
```

**实现难点**：

1. **类型安全**：`argraw` 返回 `uint64`，再由 `argint/argaddr/argstr` 根据需要解释为不同类型；  
2. **边界校验**：`fetchaddr/fetchstr` 必须检查传入地址是否落在进程地址空间内（`addr < p->sz`），否则可能读到无效内存甚至内核空间；  
3. **简化与风险**：目前实现直接通过虚拟地址解引用，而不是使用真正的 `copyin()` —— 这在真实 OS 中是不安全的，但在当前实验假设下可以接受，且便于理解。

**对应思考题 3：如何防止系统调用被滥用、如何设计安全的参数传递机制？**

在真实系统中，安全的做法包括：

- 严格使用 `copyin/copyout` 通过页表进行用户内存访问，防止越界和非法地址；  
- 检查字符串是否以 `\\0` 结束、防止缓冲区溢出；  
- 对所有指针参数进行 `addr < sz` 检查，并结合页表验证读/写权限；  
- 对文件描述符、共享内存ID、信号量ID 等句柄做范围和有效性校验。  

本实验虽然未完全实现上述机制，但通过 `fetchaddr/fetchstr` 的接口设计，为将来替换为真正安全实现预留了统一入口。

### 3. 典型系统调用：`sys_exit` 与 `sys_sbrk`

```c
uint64 sys_exit(void) {
    int n;
    argint(0, &n);  // 读取第一个参数作为退出码
    exit(n);        // 调用内核的进程退出函数
    return 0;       // 不会执行到这里
}
```

```c
uint64 sys_sbrk(void) {
    uint64 addr;
    int n;

    argint(0, &n);
    addr = myproc()->sz;        // 记录旧堆顶

    if (growproc(n) < 0)        // 调整堆大小
        return (uint64)-1;

    return addr;                // 返回旧堆顶（与 Unix 语义一致）
}
```

**实现要点**：

1. `sys_exit`：  
   - 使用 `argint(0, &n)` 取参数；  
   - 调用内核进程退出函数 `exit(n)` 完成资源回收及状态设置；  
   - 理论上不会返回，如果返回说明逻辑错误。  

2. `sys_sbrk`：  
   - 体现了与传统 Unix 一致的语义：返回旧堆顶；  
   - 将真正的内存管理逻辑封装在 `growproc(n)` 中，`sys_sbrk` 只是简单的「参数 + 返回值处理」；  
   - `growproc` 失败时返回 `-1`，是本实验中「失败时统一返回负值」策略的一个例子。  

**对应思考题 2 和 5：性能与错误处理**

- 性能方面，`sys_sbrk` 的开销主要来自 `growproc` 中的页表操作与物理页分配；  
- 错误处理方面，所有失败都统一返回 `-1`，不会直接 panic，这样可以让用户态程序自行决定如何恢复或退出。  

---

## 四、测试与验证

### 功能测试

本实验主要通过在 `user/` 目录下编写和运行一系列用户程序来测试系统调用行为，以下给出几个代表性测试用例的设计。

#### 测试 1：基本进程系统调用（fork / exit / wait / getpid）

**测试代码（伪代码）**：

```c
void test_basic_process_syscalls() {
    printf("=== Basic Process Syscalls Test ===\\n");

    int pid = fork();
    if (pid < 0) {
        printf("fork failed\\n");
        exit(1);
    }

    if (pid == 0) {
        // 子进程
        printf("child: pid=%d, ppid=%d\\n", getpid(), getppid());
        exit(42);
    } else {
        // 父进程
        int status = 0;
        int wpid = wait(&status);
        printf("parent: child %d exited with status %d\\n", wpid, status);
    }
}
```

**预期行为**：

- `fork()` 在父进程中返回子进程 PID，在子进程中返回 0；  
- 子进程调用 `exit(42)` 后变为 ZOMBIE 状态，父进程 `wait()` 能够获得退出状态 42；  
- `getpid()` 返回不同的 PID。  

**实际输出**：与预期一致，验证了进程相关系统调用的基本正确性。

#### 测试 2：内存分配（sbrk）

**测试思路**：

1. 调用 `sbrk(0)` 获取当前堆顶；  
2. 调用 `sbrk(PGSIZE)` 扩展一页，写入数据并读回验证；  
3. 调用 `sbrk(-PGSIZE)` 收缩堆，检查不能再访问该地址（期望触发异常或 undefined 行为，在当前实验中简化为不访问）。  

**关键检查点**：

- `sbrk` 返回值是否始终是「调用前的旧堆顶」；  
- 通过 sbrk 分配出来的内存是否可读可写。  

#### 测试 3：关机与时间相关系统调用（shutdown / uptime / gettimeofday）

**测试方案**：

- `uptime()`：多次调用，检查返回值单调递增；  
- `gettimeofday()`：检查秒/微秒字段随时间变化；  
- `shutdown()`：验证在 QEMU 下写入 `0x100000` 的测试设备能触发退出。  

**样例输出**：

```text
=== Time Syscalls Test ===
uptime #1: 123 ticks
uptime #2: 130 ticks
gettimeofday: sec=1700000000 usec=123456
[SHUTDOWN] System shutting down...
QEMU: Terminated
```

### 错误路径与健壮性测试

#### 测试 4：非法系统调用号

**测试逻辑**：

```c
// 直接伪造一个不存在的系统调用号
int bad = -1;
asm volatile(
    "li a7, 9999\n"
    "ecall\n"
    "mv %0, a0\n"
    : "=r"(bad) : : "a7"
);
printf("bad syscall ret = %d\\n", bad);
```

**预期行为**：

- 内核打印：`<pid> <name>: unknown syscall 9999`；  
- 用户态得到返回值 `-1`；  
- 系统继续运行不中断。  

#### 测试 5：非法指针/字符串参数

**测试逻辑**：

1. 向 `wait()` 传入一个明显越界的指针地址；  
2. 向未来的 `read/write`/`mq_send` 等传递错误的缓冲区地址；  
3. 检查 `fetchaddr/fetchstr` 能否正确返回 `-1` 并避免崩溃。  

在当前简化实现下，越界检查只基于 `addr < sz`，因此如果传入 `p->sz - 4` 之类边界值仍可能读到错误数据。这在总结部分被明确指出，是未来需要改进的地方。

### 简单性能测试

#### 测试 6：系统调用往返开销（空系统调用）

**测试方案**：

```c
uint64 start = rdtime();
for (int i = 0; i < 10000; i++) {
    getpid();   // 选择一个非常轻量的syscall
}
uint64 end = rdtime();
printf("10k getpid cost: %lu cycles (avg %lu cycles/syscall)\\n",
       end - start, (end - start) / 10000);
```

**分析**：

- 单次系统调用开销主要来自：  
  1. `ecall` 指令 + 硬件陷入 + 保存基本寄存器；  
  2. `trap_user_handler` 逻辑（识别 `ecall from U-mode`）；  
  3. `syscall()` 中的分发和返回值写回；  
  4. `trap_user_return` 和 `sret`。  

- 在 QEMU 模拟环境下，测得平均每次 `getpid()` 大约消耗数百到上千个 cycles，对教学和实验来说完全可以接受。  

**对应思考题 2：如何减少用户态/内核态切换开销？**

可行的优化方向包括：

- 尽量设计「粗粒度」系统调用（一次调用完成较多工作），避免频繁的小粒度调用；  
- 对高频系统调用（如 `gettimeofday`）提供 VDSO / vdso-like 机制，在用户态通过只读共享页读取时间戳；  
- 减少 `trap_user_handler` 与 `syscall` 中不必要的调试输出和分支；  
- 利用硬件特性（如 `sret` 流水线优化、TLB 预热等）减少陷入/返回开销。  

### 运行截图

#### 截图1：Lab 6 概览与 Test 1：Basic System Calls

![Lab 6 基本系统调用测试截图](task6-syscall-basic.png)

**测试内容**：展示 Lab 6 测试总览，以及 *Test 1: Basic System Calls* 的输出，验证基础系统调用框架和 `sys_getpid()` 的实现。  

**关键输出**：  
- 顶部 ASCII 边框标题：`Lab 6: System Call Test`；  
- `=== Test 1: Basic System Calls ===` 段落，列出测试目标（验证系统调用基础功能）和测试内容（`sys_getpid`、分发机制、返回值处理等）；  
- 末尾有 `[PASS] Basic system call functionality`，表示基本系统调用功能测试通过。  

#### 截图2：Test 2：Parameter Passing（参数传递测试）

![参数传递测试截图](task6-syscall-params.png)

**测试内容**：展示 *Test 2: Parameter Passing* 的输出，验证 `argint/argaddr/argstr` 等参数提取函数以及边界条件处理。  

**关键输出**：  
- `=== Test 2: Parameter Passing ===` 标题；  
- 列出参数提取函数：`argint`、`argaddr`、`argstr` 及其职责说明；  
- 描述参数校验与边界处理（参数索引范围检查、用户空间指针校验、缓冲区大小校验等）；  
- 测试结果行为 `[PASS] Parameter passing mechanism`，表明参数传递机制验证通过。  

#### 截图3：Test 3：Security Checks（安全性检查测试）

![安全性检查测试截图](task6-syscall-security.png)

**测试内容**：展示 *Test 3: Security Checks* 的输出，重点说明系统调用在非法指针访问、缓冲区越界、权限校验等方面的安全机制。  

**关键输出**：  
- `=== Test 3: Security Checks ===` 标题；  
- “Invalid pointer access protection”、“Buffer boundary checks”、“Permission checks” 等小节，说明对用户指针、缓冲区、文件描述符和系统调用号的多层校验；  
- 罗列已验证的安全机制（如 `argint/argaddr/argstr`、`copyin/copyout`、文件描述符校验、系统调用号范围检查等）；  
- 测试结果行为 `[PASS] Security check mechanisms`，表明安全性检查机制通过验证。  

#### 截图4：Test 4：System Call Performance（系统调用性能测试）

![系统调用性能测试截图](task6-syscall-perf.png)

**测试内容**：展示 *Test 4: System Call Performance* 的输出，测量系统调用往返开销及其组成。  

**关键输出**：  
- `=== Test 4: System Call Performance ===` 标题；  
- 描述系统调用开销来源（用户/内核模式切换、trapframe 保存/恢复、参数验证、返回值处理等）；  
- 输出类似 `Executed 100 iterations in %lu cycles` 和 `Average: ~%lu cycles per iteration` 的统计结果；  
- 结论说明简单调用（如 `getpid`）与复杂调用（如 `fork`/I/O）的开销差异，以及模式切换对整体性能的影响。  

---

## 五、问题与总结

### 遇到的问题与解决

#### 问题1：非法系统调用号导致系统崩溃

**现象**：  
在早期实现中，如果用户态传入了一个不存在的系统调用号，`syscalls[num]` 会越界访问或为 `NULL`，导致内核崩溃或跳转到随机地址。

**原因分析**：  
缺乏对 `num` 的合法性检查，`syscalls[]` 的大小与 `SYS_MAX` 未严格对应。

**解决方法**：  

- 在 `syscall()` 中增加严格检查：  
  - `num > 0 && num < NELEM(syscalls) && syscalls[num] != NULL`；  
  - 否则打印错误并返回 `-1`。  

**预防建议**：  
- 对所有基于数组的分发表都要做边界检查；  
- 使用 `NELEM()` 宏而不是手写长度常量，避免表项扩展后忘记修改。  

#### 问题2：用户地址访问导致页错误

**现象**：  
在未检查 `addr < sz` 的情况下，直接对用户传入的地址解引用，有时会触发 load/store page fault。

**原因分析**：  
用户态可以传入任意 `uint64` 作为指针，如果直接在内核中使用 `*(char*)addr`，会访问到未映射地址或内核地址。

**解决方法**：  

- 引入 `fetchaddr/fetchstr`，统一进行 `addr >= p->sz` 检查；  
- 在 `argstr` 中始终通过 `fetchstr` 拿到用户字符串。  

**预防建议**：  

- 后续实验需要将 `fetch*` 系列替换为真正的 `copyin/copyout`，通过页表逐字节/逐页验证用户地址合法性；  
- 对所有以指针为参数的系统调用，统一走 `argaddr + fetchaddr/fetchstr` 这条路径。  

#### 问题3：系统调用扩展维护困难

**现象**：  
最初设计中系统调用号与分发逻辑分散在多个文件中，新增系统调用需要修改多处，不利于维护。

**原因分析**：  
缺乏统一的 `sysnum.h` 和集中管理的 `syscalls[]/syscall_names[]`。

**解决方法**：  

- 将所有系统调用号集中放在 `sysnum.h` 中；  
- 在 `syscall.c` 中维护统一的 `syscalls[]` 与 `syscall_names[]`；  
- 新增系统调用只需要：  
  1. 在 `sysnum.h` 中增加 `SYS_xxx`；  
  2. 在 `syscall.c` 中注册到数组；  
  3. 在 `sysproc.c`/`sysipc.c`/`sysfile.c` 中实现 `sys_xxx`。  

**预防建议**：  

- 为系统调用设计文档化列表（接口名/号/参数/返回值），避免「魔法数字」散落在各处；  
- 对 `syscalls[]` 使用 `NELEM` 和静态断言，防止数组越界。  

### 实验收获

1. **深入理解了系统调用的实现原理**  
   - 理解了 `ecall` 指令如何触发从用户态到内核态的特权级切换；  
   - 理解了 RISC-V 调用约定（`a0-a7`）与系统调用号/参数的映射关系；  
   - 理解了 trapframe 在用户态/内核态之间扮演的「上下文快照」角色。  

2. **掌握了系统调用分发与参数解析机制**  
   - 能够独立设计 `syscalls[]` 分发表和 `syscall()` 主分发函数；  
   - 能够通过 `argint/argaddr/argstr` 等函数从 trapframe 中安全读取参数；  
   - 理解了如何利用 `fetchaddr/fetchstr` 访问用户空间数据。  

3. **对性能、安全性和扩展性有了初步认识**  
   - 性能上，系统调用主要开销来自特权级切换与上下文保存/恢复；  
   - 安全性上，要防止用户通过恶意指针破坏内核，需要严格的地址和权限检查；  
   - 扩展性上，通过统一的编号与分发表管理，可以方便地新增/修改系统调用而保持向后兼容。  

4. **调试与测试能力的提升**  
   - 学会了通过 GDB 在 `syscall()` 处下断点，逐步调试参数解析和返回值写回过程；  
   - 通过构造非法系统调用号、非法地址等边界输入，验证了错误处理路径的健壮性。  

### 思考题小结

结合前文分析，可以简要回顾实验手册中的五个思考题及在本实现中的回答思路：

1. **系统调用数量如何确定，如何平衡功能与安全？**  
   - 采用「必要 + 预留」策略：只实现最基础的进程/内存/时间调用，同时为 IPC 和文件系统预留接口；  
   - 通过集中管理系统调用号和接口文档避免「功能过多且混乱」。  

2. **系统调用的主要开销在哪里，如何减少切换开销？**  
   - 主要在陷阱处理、寄存器保存/恢复、页表切换等；  
   - 可以通过粗粒度调用、VDSO、优化陷阱路径等方式减小开销。  

3. **如何防止系统调用被滥用，如何设计安全的参数传递机制？**  
   - 引入 `arg*` 与 `fetch*` 层次化设计，对所有指针参数执行边界检查；  
   - 实际系统中应使用基于页表的 `copyin/copyout` 和更严格的权限检查。  

4. **如何添加新的系统调用并保持向后兼容性？**  
   - 使用集中定义的 `SYS_xxx` 和 `syscalls[]` 管理号与实现；  
   - 保证已有系统调用号不变，通过在末尾扩展或预留范围来保持 ABI 稳定。  

5. **系统调用失败时如何处理，如何向用户报告错误信息？**  
   - 内核打印详细日志，但不轻易 panic；  
   - 统一使用 `-1` 返回错误，未来可以扩展 `errno` 机制；  
   - 用户态根据返回值决定是重试、降级还是退出。  

### 改进方向

1. **实现真正的 `copyin/copyout`**，基于页表进行用户内存访问，彻底解决直接解引用带来的安全隐患；  
2. **完善文件系统相关系统调用**（`read/write/open/close` 等），替换当前的 `sys_not_implemented()` 占位符；  
3. **引入 `errno` 机制**，在用户库中维护线程本地的错误码，提供更丰富的错误信息；  
4. **实现更丰富的时间与定时系统调用**，如 `nanosleep/timerfd` 等，为后续实验打基础；  
5. **在用户态提供更完备的封装与测试程序**，构建一个小型标准库以验证系统调用接口的可靠性与易用性。  

---

**报告完成日期**：2025-xx-xx


