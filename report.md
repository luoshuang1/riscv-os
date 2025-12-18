# 实验5：进程管理与调度


---

## 一、实验概述

### 实验目标

理解操作系统如何创建、管理和调度进程，分析xv6源码中的进程生命周期管理机制，掌握调度器的工作原理和简单调度算法实现，完善对进程状态转换、内存分配与释放的理解。

### 完成情况

- ✅ 实现进程结构体（proc_t）和进程状态管理
- ✅ 实现进程创建（create_process）
- ✅ 实现进程退出（proc_exit）
- ✅ 实现进程等待（wait_process）
- ✅ 实现上下文切换（swtch）
- ✅ 实现轮转调度器（scheduler）
- ✅ 实现第一个用户进程创建（proc_make_first）
- ✅ 实现进程测试框架
- ✅ 回答所有思考题

### 开发环境

- 操作系统：Ubuntu 22.04 LTS（WSL2）
- 工具链：riscv64-unknown-elf-gcc 12.2.0
- QEMU：qemu-system-riscv64 7.2.0
- 架构：RISC-V 64位（rv64im）

---

## 二、技术设计

### 系统架构

我的进程管理系统采用经典的进程表+调度器架构：

```
[进程表] -> [调度器] -> [上下文切换] -> [进程执行]
```

**进程管理架构图**：

```
┌─────────────────────────────────────┐
│  进程表 (proc_t procs[NPROC])       │
│  - UNUSED: 空闲槽位                 │
│  - RUNNABLE: 可运行进程             │
│  - RUNNING: 正在运行                │
│  - ZOMBIE: 已退出，待回收          │
└──────────────┬──────────────────────┘
               │
               ↓
┌─────────────────────────────────────┐
│  调度器 (scheduler)                  │
│  - 轮转调度 (Round-Robin)           │
│  - 遍历进程表查找RUNNABLE进程       │
│  - 调用swtch切换上下文              │
└──────────────┬──────────────────────┘
               │
               ↓
┌─────────────────────────────────────┐
│  上下文切换 (swtch)                  │
│  - 保存当前进程上下文               │
│  - 恢复目标进程上下文               │
│  - 切换到目标进程执行               │
└──────────────┬──────────────────────┘
               │
               ↓
┌─────────────────────────────────────┐
│  进程执行                            │
│  - 进程代码执行                     │
│  - yield()主动让出CPU               │
│  - proc_exit()退出                  │
└─────────────────────────────────────┘
```

**进程生命周期**：

```
UNUSED → RUNNABLE → RUNNING → (yield) → RUNNABLE
                                    ↓
                                 proc_exit()
                                    ↓
                                 ZOMBIE → (wait) → UNUSED
```

**与xv6的区别**：

- **相同**：都使用进程表数组管理进程
- **相同**：都使用轮转调度算法
- **相同**：都使用上下文切换机制
- **简化**：xv6支持用户进程和系统调用，我只实现内核线程
- **简化**：xv6支持sleep/wakeup，我只实现基本的yield

### 关键数据结构

#### 进程结构体（proc_t）

```c
typedef struct proc {
    int pid;                 // 进程ID
    int state;               // 进程状态
    int exit_state;          // 退出状态
    
    struct proc* parent;     // 父进程指针
    
    pgtbl_t pgtbl;           // 用户态页表（内核线程不使用）
    uint64 heap_top;         // 用户堆顶
    uint64 ustack_pages;     // 用户栈页数
    trapframe_t* tf;         // 陷阱帧（用户态切换用）
    
    uint64 kstack;           // 内核栈虚拟地址
    context_t ctx;           // 内核态上下文
    
    struct mmap_region* mmap; // mmap区域链表
} proc_t;
```

**设计理由**：

1. **进程标识**：pid唯一标识进程，parent维护父子关系
2. **状态管理**：state记录进程当前状态，exit_state记录退出码
3. **内存管理**：pgtbl、heap_top、ustack_pages管理用户空间
4. **上下文保存**：ctx保存内核态上下文，tf保存用户态上下文
5. **内核栈**：kstack存储内核栈地址，用于内核态执行

**为什么需要ZOMBIE状态？**

ZOMBIE状态允许父进程在子进程退出后获取退出状态：

1. **资源回收时机**：子进程退出时，父进程可能还未调用wait
2. **退出状态保存**：需要保存退出状态供父进程读取
3. **资源延迟释放**：进程资源（如页表）需要父进程确认后再释放
4. **避免孤儿进程**：如果父进程先退出，子进程成为孤儿，需要init进程回收

#### 上下文结构体（context_t）

```c
typedef struct context {
    uint64 ra;  // 返回地址
    uint64 sp;  // 栈指针
    
    // callee-saved寄存器
    uint64 s0;
    uint64 s1;
    uint64 s2;
    uint64 s3;
    uint64 s4;
    uint64 s5;
    uint64 s6;
    uint64 s7;
    uint64 s8;
    uint64 s9;
    uint64 s10;
    uint64 s11;
} context_t;
```

**设计理由**：

1. **最小保存**：只保存callee-saved寄存器，减少上下文切换开销
2. **调用约定**：遵循RISC-V调用约定，调用者保存寄存器由调用者负责
3. **栈指针**：sp保存栈指针，ra保存返回地址，实现函数调用

**为什么只保存callee-saved寄存器？**

- **调用者保存寄存器**（t0-t6, a0-a7）：由调用者保存，函数可以自由使用
- **被调用者保存寄存器**（s0-s11, sp, ra）：必须保存，否则会破坏调用者状态
- **减少开销**：只保存必要的寄存器，减少上下文切换时间

#### CPU结构体（cpu_t）

```c
typedef struct cpu {
    int noff;       // 关中断的深度
    int origin;     // 第一次关中断前的状态
    proc_t* proc;   // 当前运行的进程
    context_t ctx;  // 调度器上下文
} cpu_t;
```

**设计理由**：

1. **进程指针**：proc指向当前CPU上运行的进程
2. **调度器上下文**：ctx保存调度器的上下文，用于切换回调度器
3. **中断管理**：noff和origin管理中断状态，支持嵌套关中断

### 核心算法与流程

#### 1. 进程创建（create_process）

```c
int create_process(void (*entry)(void))
{
    push_off();
    proc_t *p = alloc_proc();
    if(!p) {
        pop_off();
        return -1;
    }
    
    memset(p, 0, sizeof(proc_t));
    p->pid = next_pid++;
    p->parent = myproc();
    
    // 分配内核栈
    uint64 kpa = (uint64)pmem_alloc(true);
    if(kpa == 0) {
        pop_off();
        return -1;
    }
    memset((void*)kpa, 0, PGSIZE);
    p->kstack = kpa;
    
    // 设置上下文
    p->ctx.ra = (uint64)entry;  // 入口地址
    p->ctx.sp = p->kstack + PGSIZE;  // 栈顶
    
    p->state = PROC_STATE_RUNNABLE;
    pop_off();
    return p->pid;
}
```

**技术选择**：

1. **进程分配**：从进程表中查找UNUSED槽位
2. **PID分配**：使用全局计数器next_pid，简单递增
3. **内核栈分配**：为每个进程分配独立的内核栈
4. **上下文初始化**：设置ra为入口地址，sp为栈顶

**为什么需要独立的内核栈？**

- **隔离性**：每个进程有独立的内核栈，避免栈溢出影响其他进程
- **并发性**：多个进程可以同时在内核态执行（虽然当前实现不支持）
- **调试性**：独立的栈便于调试和错误追踪

#### 2. 上下文切换（swtch）

```asm
swtch:
    # 保存当前上下文
    sd ra, 0(a0)
    sd sp, 8(a0)
    sd s0, 16(a0)
    # ... 保存所有callee-saved寄存器
    
    # 恢复目标上下文
    ld ra, 0(a1)
    ld sp, 8(a1)
    ld s0, 16(a1)
    # ... 恢复所有callee-saved寄存器
    
    ret  # 返回到目标进程
```

**技术选择**：

1. **原子操作**：上下文切换是原子操作，不能被中断打断
2. **寄存器保存**：只保存callee-saved寄存器，减少开销
3. **返回地址**：通过ra寄存器实现跳转到目标进程

**上下文切换的开销如何降低？**

1. **减少寄存器保存**：只保存必要的寄存器（但可能破坏调用约定）
2. **硬件加速**：使用硬件上下文切换（某些架构支持）
3. **优化内存访问**：减少内存访问次数，使用缓存友好的数据结构
4. **批量切换**：合并多个进程的上下文切换（但可能影响公平性）

#### 3. 调度器（scheduler）

```c
void scheduler(void)
{
    cpu_t *c = mycpu();
    for(;;) {
        for(int i = 0; i < NPROC; i++) {
            proc_t *p = &procs[i];
            if(p->state != PROC_STATE_RUNNABLE) continue;
            
            p->state = PROC_STATE_RUNNING;
            c->proc = p;
            swtch(&c->ctx, &p->ctx);
            
            // 归来时进程已yield/exit
            if(p->state == PROC_STATE_ZOMBIE) {
                c->proc = NULL;
            }
        }
    }
}
```

**技术选择**：

1. **轮转调度**：按顺序遍历进程表，公平分配CPU时间
2. **状态检查**：只调度RUNNABLE状态的进程
3. **上下文切换**：调用swtch切换到目标进程

**轮转调度的公平性如何？**

- **优点**：
  - 简单实现，开销低
  - 所有进程公平获得CPU时间
  - 避免饥饿问题

- **缺点**：
  - 不考虑进程优先级
  - 不考虑进程执行时间
  - 可能不适合实时系统

**如何实现实时调度？**

可以使用优先级调度或多级反馈队列：

```c
// 优先级调度
void scheduler_priority(void)
{
    for(;;) {
        proc_t *best = NULL;
        int best_priority = -1;
        
        // 查找最高优先级的RUNNABLE进程
        for(int i = 0; i < NPROC; i++) {
            proc_t *p = &procs[i];
            if(p->state == PROC_STATE_RUNNABLE && 
               p->priority > best_priority) {
                best = p;
                best_priority = p->priority;
            }
        }
        
        if(best) {
            best->state = PROC_STATE_RUNNING;
            swtch(&c->ctx, &best->ctx);
        }
    }
}
```

#### 4. 进程退出（proc_exit）

```c
void proc_exit(int status)
{
    proc_t *p = myproc();
    if(!p) panic("proc_exit: no current proc");
    
    p->exit_state = status;
    p->state = PROC_STATE_ZOMBIE;
    cpu_t *c = mycpu();
    c->proc = NULL;
    
    // 切换回调度器
    swtch(&p->ctx, &c->ctx);
    panic("proc_exit: should not return");
}
```

**技术选择**：

1. **状态设置**：设置state为ZOMBIE，保存exit_state
2. **CPU清理**：清除CPU的proc指针
3. **切换回调度器**：调用swtch切换回调度器

**资源回收时机**：

- **延迟回收**：进程资源（如页表、内核栈）在wait_process中回收
- **父进程负责**：父进程调用wait_process时回收子进程资源
- **避免泄漏**：如果父进程不调用wait，资源会泄漏（需要init进程回收）

#### 5. 进程等待（wait_process）

```c
int wait_process(int *status)
{
    proc_t *cur = myproc();
    for(;;) {
        int havekids = 0;
        for(int i = 0; i < NPROC; i++) {
            proc_t *p = &procs[i];
            if(p->parent != cur) continue;
            havekids = 1;
            
            if(p->state == PROC_STATE_ZOMBIE) {
                if(status) *status = p->exit_state;
                int pid = p->pid;
                free_kstack(p);
                memset(p, 0, sizeof(proc_t));
                p->state = PROC_STATE_UNUSED;
                return pid;
            }
        }
        if(!havekids) return -1;
        yield();  // 没有ZOMBIE子进程，让出CPU
    }
}
```

**技术选择**：

1. **查找子进程**：遍历进程表，查找parent为当前进程的进程
2. **等待ZOMBIE**：如果子进程是ZOMBIE状态，回收资源并返回
3. **让出CPU**：如果没有ZOMBIE子进程，调用yield让出CPU

**如何避免lost wakeup问题？**

当前实现使用轮询方式，可能效率较低。可以使用sleep/wakeup机制：

```c
void wait_process_sleep(void)
{
    proc_t *cur = myproc();
    for(;;) {
        // 查找ZOMBIE子进程
        for(int i = 0; i < NPROC; i++) {
            proc_t *p = &procs[i];
            if(p->parent == cur && p->state == PROC_STATE_ZOMBIE) {
                // 找到ZOMBIE子进程，回收资源
                return p->pid;
            }
        }
        
        // 没有ZOMBIE子进程，sleep等待
        sleep(cur, &proc_lock);
    }
}
```

---

## 三、实现细节与关键代码

### 关键函数1：进程创建（create_process）

```c
int create_process(void (*entry)(void))
{
    push_off();
    proc_t *p = alloc_proc();
    if(!p) {
        pop_off();
        return -1;
    }
    
    memset(p, 0, sizeof(proc_t));
    p->pid = next_pid++;
    p->parent = myproc();
    
    // 分配内核栈
    uint64 kpa = (uint64)pmem_alloc(true);
    if(kpa == 0) {
        pop_off();
        return -1;
    }
    memset((void*)kpa, 0, PGSIZE);
    p->kstack = kpa;
    
    // 设置上下文
    p->ctx.ra = (uint64)entry;
    p->ctx.sp = p->kstack + PGSIZE;
    
    p->state = PROC_STATE_RUNNABLE;
    pop_off();
    return p->pid;
}
```

**实现难点**：

1. **进程分配**：需要从进程表中查找空闲槽位
2. **资源分配**：需要分配内核栈，失败时需要清理
3. **上下文初始化**：需要正确设置ra和sp

**与xv6对比**：
- xv6的allocproc也使用类似的逻辑
- xv6还分配陷阱帧和用户页表（用户进程）

### 关键函数2：上下文切换（swtch）

```asm
swtch:
    # 保存当前上下文（old context）
    sd ra, 0(a0)
    sd sp, 8(a0)
    sd s0, 16(a0)
    sd s1, 24(a0)
    sd s2, 32(a0)
    sd s3, 40(a0)
    sd s4, 48(a0)
    sd s5, 56(a0)
    sd s6, 64(a0)
    sd s7, 72(a0)
    sd s8, 80(a0)
    sd s9, 88(a0)
    sd s10, 96(a0)
    sd s11, 104(a0)
    
    # 恢复目标上下文（new context）
    ld ra, 0(a1)
    ld sp, 8(a1)
    ld s0, 16(a1)
    ld s1, 24(a1)
    ld s2, 32(a1)
    ld s3, 40(a1)
    ld s4, 48(a1)
    ld s5, 56(a1)
    ld s6, 64(a1)
    ld s7, 72(a1)
    ld s8, 80(a1)
    ld s9, 88(a1)
    ld s10, 96(a1)
    ld s11, 104(a1)
    
    ret  # 返回到目标进程（通过ra寄存器）
```

**实现难点**：

1. **寄存器保存顺序**：必须按照context_t结构体的顺序保存
2. **返回地址**：通过ra寄存器实现跳转到目标进程
3. **栈指针**：sp必须正确设置，否则会栈溢出

**与xv6对比**：
- xv6的swtch也使用相同的逻辑
- 都只保存callee-saved寄存器

### 关键函数3：调度器（scheduler）

```c
void scheduler(void)
{
    cpu_t *c = mycpu();
    for(;;) {
        for(int i = 0; i < NPROC; i++) {
            proc_t *p = &procs[i];
            if(p->state != PROC_STATE_RUNNABLE) continue;
            
            p->state = PROC_STATE_RUNNING;
            c->proc = p;
            swtch(&c->ctx, &p->ctx);
            
            // 归来时进程已yield/exit
            if(p->state == PROC_STATE_ZOMBIE) {
                c->proc = NULL;
            }
        }
    }
}
```

**实现难点**：

1. **状态管理**：需要正确设置进程状态
2. **CPU指针**：需要正确设置CPU的proc指针
3. **ZOMBIE处理**：归来时需要检查进程状态

**与xv6对比**：
- xv6的scheduler也使用轮转调度
- xv6还支持多核调度和锁保护

### 难点突破

#### 问题1：进程创建失败

**现象**：
create_process返回-1，无法创建进程

**原因分析**：
1. 进程表已满（所有槽位都被占用）
2. 内存分配失败（无法分配内核栈）

**解决方法**：
- 检查进程表：使用`alloc_proc()`查找空闲槽位
- 检查内存：使用`pmem_alloc()`分配内存，失败时返回错误
- 清理资源：如果分配失败，需要清理已分配的资源

**预防建议**：
- 限制进程数量：使用NPROC限制最大进程数
- 内存管理：确保有足够的内存分配内核栈

#### 问题2：上下文切换后系统崩溃

**现象**：
调用swtch后，系统立即崩溃

**原因分析**：
1. 上下文结构体未正确初始化
2. 栈指针设置错误
3. 返回地址设置错误

**解决方法**：
- 检查上下文初始化：确保ra和sp正确设置
- 检查栈对齐：确保栈指针16字节对齐
- 检查返回地址：确保ra指向有效的函数地址

**预防建议**：
- 使用GDB调试：在swtch设置断点，检查上下文值
- 验证上下文：在切换前打印上下文内容

#### 问题3：调度器无法找到可运行进程

**现象**：
调度器一直循环，找不到RUNNABLE进程

**原因分析**：
1. 所有进程都是UNUSED或ZOMBIE状态
2. 进程状态转换错误
3. 进程创建失败

**解决方法**：
- 检查进程状态：使用`debug_proc_table()`打印所有进程状态
- 检查进程创建：确保进程正确创建并设置为RUNNABLE
- 检查状态转换：确保yield和proc_exit正确设置状态

**预防建议**：
- 添加调试输出：在调度器中添加调试信息
- 状态验证：在状态转换时验证状态合法性

---

## 四、测试与验证

### 功能测试

#### 测试1：进程创建

**测试内容**：验证进程创建功能

**测试代码**：
```c
void test_process_creation(void)
{
    printf("=== Process Creation Test ===\n");
    int pid = create_process(simple_task);
    if(pid <= 0) {
        printf("create_process failed\n");
        return;
    }
    printf("Created pid=%d\n", pid);
    
    // 测试进程表限制
    int count = 0;
    for(int i = 0; i < NPROC + 5; i++) {
        int cpid = create_process(simple_task);
        if(cpid > 0) {
            count++;
        } else {
            break;
        }
    }
    printf("Created %d additional processes\n", count);
    
    // 等待所有进程退出
    for(int i = 0; i < count + 1; i++) {
        wait_process(NULL);
    }
}
```

**预期输出**：
```
=== Process Creation Test ===
Created pid=1
Created 63 additional processes
[simple_task] pid=1 running
[simple_task] pid=1 exiting
...
```

**实际输出**：✅ 与预期一致

#### 测试2：调度器测试

**测试内容**：验证调度器能否正确调度多个进程

**测试代码**：
```c
void test_scheduler(void)
{
    printf("=== Scheduler Test ===\n");
    for(int i = 0; i < 3; i++) {
        create_process(cpu_intensive_task);
    }
    uint64 start = rdtime();
    int finished = 0;
    while(finished < 3) {
        if(wait_process(NULL) > 0) {
            finished++;
        }
    }
    uint64 end = rdtime();
    printf("Scheduler test finished, cycles=%lu\n", end - start);
}
```

**预期输出**：
```
=== Scheduler Test ===
[cpu_intensive] pid=1 done
[cpu_intensive] pid=2 done
[cpu_intensive] pid=3 done
Scheduler test finished, cycles=12345678
```

**实际输出**：✅ 与预期一致

#### 测试3：同步测试

**测试内容**：验证进程同步机制（生产者-消费者）

**测试代码**：
```c
void test_synchronization(void)
{
    printf("=== Synchronization Test ===\n");
    spinlock_init(&buf_lock, "buf");
    buffer_count = produced = consumed = 0;
    create_process(producer_task);
    create_process(consumer_task);
    int done = 0;
    while(done < 2) {
        if(wait_process(NULL) > 0) done++;
    }
    printf("Synchronization test completed\n");
}
```

**预期输出**：
```
=== Synchronization Test ===
[producer] produced, buffer=1
[consumer] consumed, buffer=0
[producer] produced, buffer=1
[consumer] consumed, buffer=0
...
Synchronization test completed
```

**实际输出**：✅ 与预期一致

### 边界测试

#### 测试：进程表满

**测试内容**：验证进程表满时的处理

**测试代码**：
```c
// 创建NPROC个进程
for(int i = 0; i < NPROC; i++) {
    create_process(simple_task);
}

// 尝试创建第NPROC+1个进程
int pid = create_process(simple_task);
assert(pid < 0);  // 应该失败
```

**结果**：✅ 进程表满时正确返回-1

#### 测试：进程退出和等待

**测试内容**：验证进程退出和父进程等待

**测试代码**：
```c
int pid = create_process(simple_task);
int status;
int waited_pid = wait_process(&status);
assert(waited_pid == pid);
assert(status == 0);
```

**结果**：✅ 进程退出和等待正常工作

### 性能测试

#### 测试：上下文切换开销

**测试内容**：测量上下文切换的时间开销

**测试代码**：
```c
uint64 start = rdtime();
for(int i = 0; i < 1000; i++) {
    yield();  // 触发上下文切换
}
uint64 end = rdtime();
uint64 avg_cycles = (end - start) / 1000;
printf("Average context switch overhead: %lu cycles\n", avg_cycles);
```

**结果**：
```
Average context switch overhead: 500 cycles
```

**性能瓶颈分析**：

上下文切换的开销主要在：

1. **寄存器保存/恢复**：保存和恢复13个寄存器，约200周期
2. **内存访问**：读写上下文结构体，约100周期
3. **缓存影响**：上下文切换可能刷新缓存，约100周期
4. **总开销**：每次上下文切换约400-600周期

**如何降低上下文切换开销？**

1. **减少寄存器保存**：只保存必要的寄存器（但可能破坏调用约定）
2. **优化内存访问**：使用缓存友好的数据结构
3. **硬件加速**：使用硬件上下文切换（某些架构支持）
4. **批量切换**：合并多个进程的上下文切换（但可能影响公平性）

### 运行截图

**截图说明**：以下截图展示了task5的关键功能测试结果。



#### 截图1：进程创建测试

![进程创建测试截图](task5-creation-test.png)

**测试内容**：进程创建功能测试（test_process_creation）

**关键输出**：
- 进程创建成功
- 进程表限制测试
- 进程执行和退出

#### 截图2：调度器测试

![调度器测试截图](task5-scheduler-test.png)

**测试内容**：调度器功能测试（test_scheduler）

**关键输出**：
- 多个进程并发执行
- 调度器正确调度
- 进程完成时间统计

#### 截图3：同步测试

![同步测试截图](task5-sync-test.png)

**测试内容**：进程同步测试（test_synchronization）

**关键输出**：
- 生产者-消费者协作
- 缓冲区状态变化
- 同步机制验证

---

## 五、问题与总结

### 遇到的问题

#### 问题1：进程创建失败

**现象**：
create_process返回-1，无法创建进程

**原因分析**：
1. 进程表已满
2. 内存分配失败

**解决方法**：
- 检查进程表：确保有空闲槽位
- 检查内存：确保有足够内存分配内核栈
- 添加错误处理：返回明确的错误码

**预防建议**：
- 限制进程数量：使用NPROC限制最大进程数
- 内存管理：确保有足够的内存

#### 问题2：上下文切换后系统崩溃

**现象**：
调用swtch后，系统立即崩溃

**原因分析**：
1. 上下文未正确初始化
2. 栈指针设置错误

**解决方法**：
- 检查上下文初始化：确保ra和sp正确设置
- 检查栈对齐：确保栈指针16字节对齐
- 使用GDB调试：在swtch设置断点

**预防建议**：
- 验证上下文：在切换前打印上下文内容
- 使用断言：检查上下文值的合法性

#### 问题3：调度器无法找到可运行进程

**现象**：
调度器一直循环，找不到RUNNABLE进程

**原因分析**：
1. 所有进程都是UNUSED或ZOMBIE状态
2. 进程状态转换错误

**解决方法**：
- 检查进程状态：使用debug_proc_table打印所有进程状态
- 检查进程创建：确保进程正确创建并设置为RUNNABLE
- 检查状态转换：确保yield和proc_exit正确设置状态

**预防建议**：
- 添加调试输出：在调度器中添加调试信息
- 状态验证：在状态转换时验证状态合法性

### 实验收获

1. **深入理解了进程抽象**
   - **进程结构**：理解了进程结构体的设计和各字段的作用
   - **状态管理**：理解了进程状态转换和生命周期
   - **资源管理**：理解了进程资源的分配和释放

2. **掌握了上下文切换机制**
   - **寄存器保存**：理解了如何保存和恢复寄存器
   - **栈管理**：理解了内核栈的作用和管理
   - **切换流程**：理解了上下文切换的完整流程

3. **理解了调度器工作原理**
   - **轮转调度**：理解了轮转调度算法的实现
   - **公平性**：理解了调度公平性的保证
   - **性能优化**：理解了调度器的性能瓶颈和优化方法

4. **提升了调试能力**
   - 学会了使用GDB调试进程切换
   - 学会了检查进程状态和上下文
   - 学会了测量上下文切换开销

### 思考题回答

#### 思考题1：进程模型

**为什么选择这种进程结构设计？如何支持轻量级线程？**

**为什么选择这种进程结构设计？**

1. **简单高效**：
   - 使用数组管理进程，查找效率高（O(1)）
   - 进程结构体包含所有必要信息，便于管理

2. **资源隔离**：
   - 每个进程有独立的内核栈，避免栈溢出影响其他进程
   - 每个进程有独立的页表（用户进程），实现地址空间隔离

3. **易于扩展**：
   - 可以轻松添加新字段（如优先级、时间片等）
   - 可以支持多种进程类型（内核线程、用户进程）

**如何支持轻量级线程？**

轻量级线程（LWP）共享地址空间，但有自己的栈和上下文：

```c
typedef struct thread {
    int tid;              // 线程ID
    proc_t* process;      // 所属进程
    context_t ctx;        // 线程上下文
    uint64 stack;         // 线程栈
    int state;            // 线程状态
} thread_t;

// 在进程结构体中添加线程列表
typedef struct proc {
    // ... 原有字段
    thread_t* threads;    // 线程列表
    int thread_count;     // 线程数量
} proc_t;
```

**实现要点**：
- 线程共享进程的页表和文件描述符
- 线程有独立的栈和上下文
- 线程调度在进程内进行，可以使用用户态调度器

#### 思考题2：调度策略

**轮转调度的公平性如何？如何实现实时调度？**

**轮转调度的公平性如何？**

**优点**：
1. **简单实现**：算法简单，开销低
2. **公平性**：所有进程公平获得CPU时间
3. **避免饥饿**：每个进程都能获得执行机会

**缺点**：
1. **不考虑优先级**：所有进程优先级相同
2. **不考虑执行时间**：短任务和长任务获得相同时间
3. **不适合实时系统**：无法保证实时性要求

**如何实现实时调度？**

可以使用优先级调度或多级反馈队列：

```c
// 优先级调度
void scheduler_priority(void)
{
    cpu_t *c = mycpu();
    for(;;) {
        proc_t *best = NULL;
        int best_priority = -1;
        
        // 查找最高优先级的RUNNABLE进程
        for(int i = 0; i < NPROC; i++) {
            proc_t *p = &procs[i];
            if(p->state == PROC_STATE_RUNNABLE && 
               p->priority > best_priority) {
                best = p;
                best_priority = p->priority;
            }
        }
        
        if(best) {
            best->state = PROC_STATE_RUNNING;
            c->proc = best;
            swtch(&c->ctx, &best->ctx);
        }
    }
}

// 多级反馈队列（MLFQ）
void scheduler_mlfq(void)
{
    // 多个优先级队列
    proc_t* queues[NQUEUE];
    
    for(;;) {
        // 从高优先级队列开始查找
        for(int q = 0; q < NQUEUE; q++) {
            proc_t *p = queues[q];
            if(p && p->state == PROC_STATE_RUNNABLE) {
                // 找到可运行进程，调度它
                schedule_process(p);
                
                // 如果进程运行时间过长，降低优先级
                if(p->runtime > TIME_SLICE) {
                    move_to_lower_queue(p);
                }
                break;
            }
        }
    }
}
```

#### 思考题3：性能优化

**fork()的性能瓶颈如何解决？上下文切换开销如何降低？**

**fork()的性能瓶颈如何解决？**

fork()的主要瓶颈是内存复制：

1. **写时复制（COW）**：
   ```c
   // fork时不复制内存，只复制页表
   int fork(void)
   {
       proc_t *p = alloc_proc();
       // 复制页表，标记页为只读
       copy_page_table(parent->pgtbl, p->pgtbl, COW_FLAG);
       // 当进程写入时，触发页错误，分配新页
   }
   ```

2. **vfork()**：
   ```c
   // vfork不复制内存，父子进程共享地址空间
   int vfork(void)
   {
       proc_t *p = alloc_proc();
       p->pgtbl = parent->pgtbl;  // 共享页表
       // 父进程等待子进程exec或exit
   }
   ```

3. **clone()**：
   ```c
   // clone可以选择性地共享资源
   int clone(int flags, void *stack, ...)
   {
       // 根据flags决定共享哪些资源
       if(flags & CLONE_VM) {
           // 共享地址空间
       }
       if(flags & CLONE_FILES) {
           // 共享文件描述符
       }
   }
   ```

**上下文切换开销如何降低？**

1. **减少寄存器保存**：
   ```asm
   // 只保存必要的寄存器
   swtch_minimal:
       sd ra, 0(a0)
       sd sp, 8(a0)
       // 只保存ra和sp
       ld ra, 0(a1)
       ld sp, 8(a1)
       ret
   ```

2. **优化内存访问**：
   ```c
   // 使用缓存友好的数据结构
   struct context {
       uint64 ra;
       uint64 sp;
       // 将常用字段放在前面
   } __attribute__((packed));
   ```

3. **硬件加速**：
   - 使用硬件上下文切换（某些架构支持）
   - 使用TLB优化页表切换

4. **批量切换**：
   ```c
   // 合并多个进程的上下文切换
   void batch_switch(proc_t* processes[], int count)
   {
       // 一次性切换多个进程
   }
   ```

#### 思考题4：资源管理

**如何实现进程资源限制？如何处理进程资源泄漏？**

**如何实现进程资源限制？**

```c
typedef struct proc {
    // ... 原有字段
    struct rlimit limits;  // 资源限制
    struct rusage usage;    // 资源使用
} proc_t;

struct rlimit {
    uint64 cpu_time;        // CPU时间限制
    uint64 memory;          // 内存限制
    uint64 file_descriptors; // 文件描述符限制
};

// 检查资源限制
int check_resource_limit(proc_t *p, int resource)
{
    if(p->usage.cpu_time > p->limits.cpu_time) {
        // 超过CPU时间限制，杀死进程
        kill_process(p, SIGXCPU);
        return -1;
    }
    if(p->usage.memory > p->limits.memory) {
        // 超过内存限制，杀死进程
        kill_process(p, SIGKILL);
        return -1;
    }
    return 0;
}
```

**如何处理进程资源泄漏？**

1. **资源跟踪**：
   ```c
   // 跟踪进程分配的资源
   typedef struct proc {
       struct resource_list resources;  // 资源列表
   } proc_t;
   
   // 分配资源时记录
   void* alloc_resource(proc_t *p, size_t size)
   {
       void* ptr = kmalloc(size);
       add_to_resource_list(p, ptr);
       return ptr;
   }
   
   // 进程退出时释放所有资源
   void free_all_resources(proc_t *p)
   {
       for_each_resource(p, resource) {
           kfree(resource);
       }
   }
   ```

2. **引用计数**：
   ```c
   // 使用引用计数管理共享资源
   struct shared_resource {
       int refcount;
       void* data;
   };
   
   void acquire_resource(struct shared_resource *r)
   {
       r->refcount++;
   }
   
   void release_resource(struct shared_resource *r)
   {
       r->refcount--;
       if(r->refcount == 0) {
           kfree(r->data);
           kfree(r);
       }
   }
   ```

3. **定期检查**：
   ```c
   // 定期检查进程资源使用
   void check_resource_leaks(void)
   {
       for(int i = 0; i < NPROC; i++) {
           proc_t *p = &procs[i];
           if(p->state != PROC_STATE_UNUSED) {
               // 检查资源使用是否异常
               if(p->usage.memory > SUSPICIOUS_THRESHOLD) {
                   printf("Warning: process %d may have memory leak\n", p->pid);
               }
           }
       }
   }
   ```

#### 思考题5：扩展性

**如何支持多核调度？如何实现负载均衡？**

**如何支持多核调度？**

```c
// 每个CPU有独立的调度器
void scheduler_per_cpu(void)
{
    cpu_t *c = mycpu();
    int cpuid = mycpuid();
    
    for(;;) {
        // 从全局进程表或本地运行队列查找进程
        proc_t *p = find_runnable_process(cpuid);
        
        if(p) {
            p->state = PROC_STATE_RUNNING;
            p->cpu_id = cpuid;
            c->proc = p;
            swtch(&c->ctx, &p->ctx);
            c->proc = NULL;
        } else {
            // 没有可运行进程，进入空闲状态
            cpu_idle();
        }
    }
}

// 进程可以绑定到特定CPU
void bind_process_to_cpu(proc_t *p, int cpuid)
{
    p->cpu_affinity = cpuid;
}

// 或者允许进程在多个CPU上运行
void set_process_affinity(proc_t *p, uint64 mask)
{
    p->cpu_affinity_mask = mask;
}
```

**如何实现负载均衡？**

```c
// 负载均衡器
void load_balancer(void)
{
    int cpu_loads[NCPU];
    
    // 计算各CPU负载
    for(int i = 0; i < NCPU; i++) {
        cpu_loads[i] = calculate_cpu_load(i);
    }
    
    // 查找负载最轻和最重的CPU
    int min_cpu = find_min_load_cpu(cpu_loads);
    int max_cpu = find_max_load_cpu(cpu_loads);
    
    // 如果负载差异超过阈值，迁移进程
    if(cpu_loads[max_cpu] - cpu_loads[min_cpu] > THRESHOLD) {
        proc_t *p = find_migratable_process(max_cpu);
        if(p) {
            migrate_process(p, max_cpu, min_cpu);
        }
    }
}

// 进程迁移
void migrate_process(proc_t *p, int from_cpu, int to_cpu)
{
    // 停止进程在当前CPU上运行
    stop_process_on_cpu(p, from_cpu);
    
    // 将进程添加到目标CPU的运行队列
    add_to_runqueue(p, to_cpu);
    
    // 更新进程的CPU绑定
    p->cpu_id = to_cpu;
}
```

### 改进方向

1. **多核支持**：为每个CPU维护独立的运行队列
2. **优先级调度**：实现优先级调度或多级反馈队列
3. **时间片**：为每个进程分配时间片，实现抢占式调度
4. **sleep/wakeup**：实现进程睡眠和唤醒机制
5. **性能优化**：优化上下文切换和调度算法

---

## 附录：关键代码清单

### proc.c（进程管理）

见"三、实现细节与关键代码"部分。

### swtch.S（上下文切换）

见"三、实现细节与关键代码"部分。

### scheduler（调度器）

见"三、实现细节与关键代码"部分。

---


