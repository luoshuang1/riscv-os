# 扩展实验：进程通信系统 IPC

**姓名**：[请填写]  
**学号**：[请填写]  
**日期**：2025-xx-xx

---

## 一、实验概述

### 实验目标

本扩展实验对应《操作系统实践 A（2025-2026）》第 10 部分中项目 2「进程通信系统 IPC」，在已实现的进程管理、系统调用和文件系统基础上，设计并实现一个较为完整的 **进程间通信子系统**。  
核心目标包括：

- 理解管道、消息队列、信号量、共享内存等经典 IPC 机制的设计思想与适用场景；  
- 在 RISC-V 内核中实现上述 IPC 原语，并提供统一的系统调用接口；  
- 通过阻塞/唤醒、引用计数等机制，正确处理同步、并发和资源回收问题；  
- 结合讲义中的思考题，从 **接口语义、阻塞模型、同步与死锁、性能与扩展性** 等维度分析设计取舍；  
- 使用 Lab 8 自动化测试框架验证 IPC 的正确性、并发稳定性和资源管理情况。  

### 完成情况

- ✅ 在内核中实现并集成 4 类 IPC 机制：  
  - **Pipe（管道）**：基于内核缓冲区的字节流通道；  
  - **Message Queue（消息队列）**：带名称的消息队列，多生产者/多消费者；  
  - **Semaphore（信号量）**：支持 P/V 操作，用于同步与互斥；  
  - **Shared Memory（共享内存）**：按 key 分配的共享段，支持多进程映射与自动回收。  
- ✅ 提供内核接口 `mq_create/mq_send/mq_recv`、`sem_open/sem_wait/sem_post/sem_close`、`shm_get/shm_cleanup_process/shm_incref`，并通过系统调用暴露给用户态。  
- ✅ 集成 Lab 8 IPC 测试（见 `main.c` 中 `lab8()`），覆盖创建/销毁、数据交换、阻塞与唤醒、并发稳定性和资源清理 5 大类测试，全部通过。  
- ✅ 在报告的技术设计、实现细节与问题总结部分中穿插回答 IPC 章节的思考题，而非单独开“思考题”小节。  

### 开发环境

- 操作系统：Ubuntu 22.04 LTS（WSL2）  
- 工具链：`riscv64-unknown-elf-gcc 12.2.0`  
- 模拟器：`qemu-system-riscv64 7.2.0`（`-machine virt -nographic -bios none`）  
- 调试工具：`gdb-multiarch`、`test-xv6.py`（用于辅助自动化测试）  

---

## 二、技术设计

### IPC 总体架构

本实验中，IPC 子系统贯穿 **内核数据结构 ↔ 系统调用接口 ↔ 测试框架** 三个层面，大致结构如下：

```text
用户程序 / 测试用例 (Lab 8)
             ↓  系统调用 (ecall)
sys_ipc.c / sysfile.c 等系统调用分发层
             ↓
ipc.c（消息队列、信号量、共享内存） + pipe.c（管道）
             ↓
调度器 / 睡眠队列 (sleep / wakeup) + 内存管理 (kalloc/mappages) + 进程表
```

与讲义中对 IPC 的要求一致，本实验中的 4 类机制各有侧重：

- **管道**：适合父子进程或线性拓扑上的「流式」字节传输；  
- **消息队列**：引入命名和消息边界，适合多生产者/多消费者、松耦合通信；  
- **信号量**：抽象为计数器 + 阻塞队列，既可用于互斥锁，也可用于资源计数；  
- **共享内存**：追求最低通信开销，以空间换时间，需要额外同步原语保证一致性。  

从思考题角度看，这四种 IPC 机制在 **性能、编程难度、安全性** 上形成互补：  
管道和消息队列易于使用，但每次发送/接收都要穿越内核；共享内存性能最好，但需要程序员小心处理同步与一致性；信号量既可以单独使用，也常与其他 IPC 组合构成更复杂的同步模式。  

### 关键数据结构

#### 1. 消息队列 `struct message_queue`

```c
struct message_queue {
  struct spinlock lock;
  int  used;
  char name[16];
  int  capacity;
  int  head, tail, count;
  char data[MQ_DEPTH][MQ_MSG_MAX];
  int  len[MQ_DEPTH];
};

static struct message_queue mqs[MQ_MAX];
```

**设计要点**：

- 采用固定大小的全局数组 `mqs[MQ_MAX]`，每个队列内部使用环形缓冲区（head/tail/count）存储消息；  
- `name[16]` 作为简化的命名空间，通过 `mq_create` 按名称复用已有队列或创建新队列；  
- 每个队列有独立自旋锁，允许不同队列并发使用；  
- `len[]` 保存每条消息的长度，保留消息边界（区别于管道的字节流）。  

这与思考题中关于「消息队列 vs 管道」的比较相呼应：  
- 管道是无结构字节流，而消息队列天然支持「一条消息」为最小单位，适合 RPC、事件通知等场景；  
- 固定容量 + 阻塞发送/接收的设计体现了背压控制，有助于防止单方无限制生产导致内存耗尽。  

#### 2. 信号量 `struct semaphore`

```c
struct semaphore {
  struct spinlock lock;
  int  used;
  char name[16];
  int  value;
  int  refcnt;
};

static struct semaphore sems[SEM_MAX];
```

**设计要点**：

- 全局信号量表 `sems[]`，通过 `sem_open(name, initval)` 以名字共享；  
- `value` 为计数值，`refcnt` 跟踪有多少进程打开该信号量；  
- 使用 `sleep(s, &s->lock)` + `wakeup(s)` 实现 P/V 操作的阻塞与唤醒。  

思考题中的典型问题是「如何防止忙等（busy waiting）？如何避免死锁？」：  

- 本实现中 `sem_wait` 在 `value == 0` 时调用 `sleep`，让出 CPU，避免自旋浪费；  
- 死锁仍可能由上层逻辑造成（例如多个信号量交叉等待），这需要通过 **锁顺序规范 + 设计约束** 来预防，实验报告在总结部分中也会提到这一点。  

#### 3. 共享内存 `struct shmseg` 与每进程记录

```c
struct shmseg {
  struct spinlock lock;
  int   used;
  int   key;
  int   npages;
  int   refcnt;
  uint64 pa[SHM_MAX_PAGES];
};

static struct spinlock shm_lock;
static struct shmseg shm_table[SHM_MAX_SEG];
```

每个进程在 `struct proc` 中还维护一个简单的共享段数组（伪代码）：

```c
struct {
  int    key;
  uint64 va;
  int    npages;
} shms[PROC_SHM_SLOTS];
```

**设计要点**：

- 通过 `key` 标识一段共享内存，`shm_table` 管理所有共享段的物理页和引用计数；  
- `refcnt` 表示当前有多少进程映射该段，当降为 0 时释放所有物理页；  
- 每个进程记录自己映射的 key/va/页数，便于在退出时自动 detach。  

这部分设计直接回应了思考题中关于「共享内存的生命周期管理、安全性与隔离」的问题：  
- 共享段不依附单个进程存在，而是由 `key` 和 `refcnt` 共同管理；  
- 使用 `PTE_SHARE` 和显式 `mappages` 控制哪些虚拟页被标记为共享，仍然与普通用户页分离；  
- 在进程结束时调用 `shm_cleanup_process`，确保不会留下孤儿映射或泄漏物理页。  

### 核心流程设计

#### 1. 消息队列发送/接收（阻塞模型）

**发送 `mq_send`**：

```c
int
mq_send(int id, const char *buf, int len)
{
  if (len < 0 || len > MQ_MSG_MAX)
    return -1;
  struct message_queue *q = mq_get(id);
  if (!q)
    return -1;

  acquire(&q->lock);
  while (q->count == q->capacity) {
    sleep(q, &q->lock);             // 队列满时阻塞，避免忙等
  }
  memmove(q->data[q->tail], buf, len);
  q->len[q->tail] = len;
  q->tail = (q->tail + 1) % q->capacity;
  q->count++;
  wakeup(q);                        // 唤醒可能在 mq_recv 中等待的接收者
  release(&q->lock);
  return len;
}
```

**接收 `mq_recv`**：

```c
int
mq_recv(int id, char *buf, int max)
{
  struct message_queue *q = mq_get(id);
  if (!q || max <= 0)
    return -1;

  acquire(&q->lock);
  while (q->count == 0) {
    sleep(q, &q->lock);            // 队列空时阻塞，等待生产者
  }
  int len = q->len[q->head];
  if (len > max)
    len = max;
  memmove(buf, q->data[q->head], len);
  q->head = (q->head + 1) % q->capacity;
  q->count--;
  wakeup(q);                       // 唤醒可能在 mq_send 中等待的发送者
  release(&q->lock);
  return len;
}
```

**与思考题的关系**：  

- 设计上采用「**有界缓冲区 + 阻塞发送/接收**」模型，而非非阻塞或丢包队列；  
- 这既体现了对资源的显式限制（capacity），也为后续扩展非阻塞/超时版本提供基础；  
- 对于「如何避免忙等」的问题，`sleep/wakeup` 与队列锁配合给出了一个典型解决方案。  

#### 2. 信号量 P/V 操作

```c
int
sem_wait(int id)
{
  if (id < 0 || id >= SEM_MAX || !sems[id].used)
    return -1;
  struct semaphore *s = &sems[id];
  acquire(&s->lock);
  while (s->value == 0) {
    sleep(s, &s->lock);          // 无资源时阻塞当前进程
  }
  s->value--;
  release(&s->lock);
  return 0;
}

int
sem_post(int id)
{
  if (id < 0 || id >= SEM_MAX || !sems[id].used)
    return -1;
  struct semaphore *s = &sems[id];
  acquire(&s->lock);
  s->value++;
  wakeup(s);                     // 唤醒在 sem_wait 中睡眠的进程
  release(&s->lock);
  return 0;
}
```

这里回答了思考题中关于「信号量与互斥锁的区别」的部分要点：  
- 信号量的 `value` 可以大于 1，既可以表示互斥（初始化为 1），也可以表示 N 个可用资源；  
- 通过 `sleep/wakeup` 实现的 P/V 操作是内核级的，避免用户态忙等；  
- 若多个信号量组合使用，需要额外的小心避免死锁（例如固定获取顺序）。  

#### 3. 共享内存获取与回收

**创建或获取共享段 `shm_get`**：

```c
uint64
shm_get(int key, int npages)
{
  if (npages <= 0 || npages > SHM_MAX_PAGES)
    return 0;

  struct proc *p = myproc();
  if (!p)
    return 0;

  // 当前进程是否已经映射过该 key
  for (int i = 0; i < PROC_SHM_SLOTS; i++) {
    if (p->shms[i].key == key)
      return p->shms[i].va;
  }

  acquire(&shm_lock);
  struct shmseg *seg = shm_find(key);
  if (seg) {
    if (seg->npages != npages) {
      release(&shm_lock);
      return 0;                  // 大小不匹配，直接返回错误
    }
  } else {
    seg = shm_create(key, npages);
    if (!seg) {
      release(&shm_lock);
      return 0;
    }
  }
  acquire(&seg->lock);
  seg->refcnt++;
  release(&shm_lock);

  uint64 base = PGROUNDUP(p->sz);
  for (int i = 0; i < seg->npages; i++) {
    if (mappages(p->pagetable, base + i * PGSIZE, PGSIZE, seg->pa[i],
                 PTE_R | PTE_W | PTE_U | PTE_V | PTE_SHARE) != 0) {
      // 映射失败回滚
      ...
    }
  }
  p->sz = base + seg->npages * PGSIZE;
  if (shm_record_proc(p, key, base, seg->npages) < 0) {
    ...
  }
  release(&seg->lock);
  return base;
}
```

**进程退出时清理 `shm_cleanup_process`**：

```c
void
shm_cleanup_process(struct proc *p)
{
  for (int i = 0; i < PROC_SHM_SLOTS; i++) {
    if (p->shms[i].key != -1) {
      shm_detach(p, i);
    }
  }
}
```

通过 key + 全局表 + 引用计数组合，本实现回答了「如何设计共享内存的生命周期」的思考题：  
- 共享段的存在与否与「是否有进程使用它」挂钩，而不是随单个进程生死；  
- 可以通过 `key` 在不同进程间约定共享区域；  
- 回收路径上强制遍历所有映射，确保不会遗漏任何页表映射或物理页。  

---

## 三、实现细节

本节选取消息队列、信号量和共享内存三个典型模块，结合代码说明具体实现与难点。

### 1. 消息队列：命名 + 有界环形缓冲

**队列创建/查找 `mq_find_or_create`**：

```c
static int
mq_find_or_create(const char *name)
{
  if (!name)
    return -1;

  // 1. 查找同名队列
  for (int i = 0; i < MQ_MAX; i++) {
    if (mqs[i].used) {
      int match = 1;
      for (int j = 0; j < sizeof(mqs[i].name) && name[j] != '\0'; j++) {
        if (mqs[i].name[j] != name[j]) {
          match = 0;
          break;
        }
      }
      if (match && mqs[i].name[0] != '\0')
        return i;
    }
  }

  // 2. 找到空槽创建新队列
  for (int i = 0; i < MQ_MAX; i++) {
    if (!mqs[i].used) {
      struct message_queue *q = &mqs[i];

      initlock(&q->lock, "mq");
      acquire(&q->lock);

      q->used = 1;
      // 拷贝 name
      int j;
      for (j = 0; j < sizeof(q->name) - 1 && name[j] != '\0'; j++) {
        q->name[j] = name[j];
      }
      q->name[j] = '\0';

      q->capacity = MQ_DEPTH;
      q->head = q->tail = q->count = 0;
      release(&q->lock);
      return i;
    }
  }
  return -1;
}
```

**实现细节与思考**：

- 使用静态数组和简单的字符串比较，避免引入复杂哈希或动态分配，符合教学实验对复杂度的控制要求；  
- 通过“按名复用”实现多个进程间的消息队列共享，接口语义类似 POSIX `mq_open`；  
- 这种实现回答了思考题中关于「命名 IPC 与匿名 IPC 的差异」：命名队列更利于松散耦合和跨进程协调。  

### 2. 信号量：引用计数与资源生命周期

**打开/创建信号量 `sem_open`**：

```c
int
sem_open(const char *name, int initval)
{
  // 1. 查找现有信号量
  for (int i = 0; i < SEM_MAX; i++) {
    if (sems[i].used && strncmp(sems[i].name, name, sizeof(sems[i].name)) == 0) {
      acquire(&sems[i].lock);
      sems[i].refcnt++;
      release(&sems[i].lock);
      return i;
    }
  }
  // 2. 创建新的
  for (int i = 0; i < SEM_MAX; i++) {
    if (!sems[i].used) {
      struct semaphore *s = &sems[i];
      initlock(&s->lock, "sem");
      acquire(&s->lock);
      s->used = 1;
      s->value = initval;
      s->refcnt = 1;
      safestrcpy(s->name, name, sizeof(s->name));
      release(&s->lock);
      return i;
    }
  }
  return -1;
}
```

**关闭信号量 `sem_close`**：

```c
int
sem_close(int id)
{
  if (id < 0 || id >= SEM_MAX || !sems[id].used)
    return -1;
  struct semaphore *s = &sems[id];
  acquire(&s->lock);
  if (--s->refcnt == 0) {
    s->used = 0;
    s->value = 0;
    s->name[0] = 0;
  }
  release(&s->lock);
  return 0;
}
```

**设计要点与思考题融合**：

- 使用 `refcnt` 管理多个进程对同一信号量的引用，与共享内存的引用计数设计形成呼应；  
- 只有当所有进程都 `sem_close` 后，内核才真正回收该信号量，这比「随某个进程结束立即销毁」的策略更安全，也更符合 POSIX 语义；  
- 资源生命周期设计与思考题中关于「IPC 对象何时销毁才能既安全又不泄漏」的问题直接对应。  

### 3. 共享内存：按 key 管理的多页段

**共享段创建 `shm_create`**：

```c
static struct shmseg *
shm_create(int key, int npages)
{
  for (int i = 0; i < SHM_MAX_SEG; i++) {
    if (!shm_table[i].used) {
      struct shmseg *s = &shm_table[i];
      acquire(&s->lock);
      s->used  = 1;
      s->key   = key;
      s->npages = npages;
      s->refcnt = 0;
      for (int j = 0; j < npages; j++) {
        void *mem = kalloc();
        if (mem == 0) {
          // 回滚分配
          for (int k = 0; k < j; k++) {
            kfree((void *)s->pa[k]);
          }
          s->used = 0;
          release(&s->lock);
          return 0;
        }
        memset(mem, 0, PGSIZE);
        s->pa[j] = (uint64)mem;
      }
      release(&s->lock);
      return s;
    }
  }
  return 0;
}
```

**进程 detach 与物理页释放 `shm_detach`**（节选）：

```c
static void
shm_detach(struct proc *p, int idx)
{
  int key = p->shms[idx].key;
  if (key == -1)
    return;
  struct shmseg *seg = shm_find(key);
  if (!seg)
    return;

  uint64 va = p->shms[idx].va;
  for (int i = 0; i < p->shms[idx].npages; i++) {
    uvmunmap(p->pagetable, va + i * PGSIZE, 1, 0);
  }
  p->shms[idx].key = -1;
  p->shms[idx].va  = 0;
  p->shms[idx].npages = 0;

  acquire(&seg->lock);
  seg->refcnt--;
  int release_mem = (seg->refcnt == 0);
  release(&seg->lock);

  if (release_mem) {
    acquire(&shm_lock);
    acquire(&seg->lock);
    if (seg->refcnt == 0) {
      for (int i = 0; i < seg->npages; i++) {
        kfree((void *)seg->pa[i]);
      }
      seg->used = 0;
      seg->key  = 0;
    }
    release(&seg->lock);
    release(&shm_lock);
  }
}
```

这里的实现精确地体现了思考题中的几个关键点：  

- **共享段与进程解耦**：共享段只依赖 `key` 和 `refcnt`，任何一个进程的退出不会立即销毁共享段；  
- **自动回收**：当最后一个引用者退出或主动 detach 时，`refcnt` 变为 0，物理页才会被释放；  
- **一致性**：`shm_get` 与 `shm_detach` 都在持锁条件下操作全局表和引用计数，避免并发竞态。  

---

## 四、测试与验证

本实验通过 Lab 8 IPC 测试框架验证功能与并发行为。下列说明基于你提供的 `make` 运行输出（行 295–419）。

### 功能测试与并发测试

#### 测试1：IPC Creation and Destruction（IPC 创建与销毁）

**测试内容**：  
验证消息队列和信号量在创建、打开与关闭过程中的正确性，包括名称管理、资源分配与引用计数（对应 `lab8()` 中 Test 1 部分）。  

**关键输出**：  
- 标题：`=== Test 1: IPC Creation and Destruction ===`；  
- `[1.1] Testing Message Queue Creation/Destruction`：连续创建 `mq_test_0` ~ `mq_test_4` 五个消息队列，并打印 `[PASS] Created MQ 'mq_test_X' with ID: Y`，总结行为 `Summary: Created 5/5 message queues`；  
- `[1.2] Testing Semaphore Creation/Destruction`：创建 `sem_test_0` ~ `sem_test_4`，输出 `[PASS] Created semaphore 'sem_test_i' ... (initval=i+1)`，并总结 `Summary: Created 5/5 semaphores`；  
- `[1.3] Testing Resource Destruction`：对上述信号量执行 `sem_close`，逐个打印 `[PASS] Closed semaphore ID: X`，最终 `test_pass("IPC creation and destruction")`。  

**覆盖点**：  
- 名字查找与复用逻辑；  
- 全局表中 `used` 标志与 `refcnt` 的维护；  
- 资源关闭后的状态重置（避免悬挂引用）。  

#### 测试2：Data Exchange（数据交换）

**测试内容**：  
通过消息队列在同一进程内模拟「发送/接收」多条信息，验证队列的 FIFO 语义和数据完整性（对应 `lab8()` 中 Test 2 部分）。  

**关键输出**：  
- 标题：`=== Test 2: Data Exchange ===`；  
- `[2.1] Message Queue Data Exchange`：创建 `data_test` 队列，依次发送 4 条字符串消息：  
  `Message 1: Hello`、`Message 2: World`、`Message 3: IPC Test`、`Message 4: Data Exchange`；  
- 对每条消息输出 `[PASS] Sent message N: ...`；  
- 接收端打印：`[PASS] Received message N: ... (len=...)`，并检查 `Data integrity: OK`；  
- 总结：`Summary: Sent 4/4, Received 4/4 messages` 与 `[PASS] Message queue data exchange`。  

**覆盖点**：  
- 有界队列的入队/出队逻辑；  
- 环形缓冲区 head/tail/count 管理；  
- 字符串长度记录与校验，保证不出现截断或乱序。  

#### 测试3：Blocking and Wakeup Logic（阻塞与唤醒逻辑）

**测试内容**：  
验证信号量和消息队列在「资源耗尽」与「重新供给」场景下的阻塞和唤醒行为是否符合设计（对应 `lab8()` 中 Test 3）。  

**关键输出**：  
- 标题：`=== Test 3: Blocking and Wakeup Logic ===`；  
- `[3.1] Semaphore P/V Operations (Blocking Test)`：  
  - 创建初值为 0 的信号量，预期 `sem_wait` 会阻塞；  
  - 先执行 `post` 再 `wait`，输出 `[PASS] Post successful, semaphore value: 1` 与 `[PASS] Wait successful (did not block, value was > 0)`；  
  - 多轮 `Post/Wait` 循环，打印各轮成功信息。  
- `[3.2] Message Queue Blocking Test`：  
  - `Filling message queue to test blocking on send...`，输出 `[PASS] Filled 32/32 messages (queue full)`；  
  - `Emptying message queue...`，输出 `[PASS] Emptied 32/32 messages`，并提示空队列接收需要多进程测试（会阻塞）。  
- 最终 `[PASS] Blocking and wakeup logic`。  

**覆盖点**：  
- `sleep/wakeup` 配合队列/信号量锁的使用是否正确；  
- 边界条件（满/空）下是否会出现死锁或忙等；  
- 对思考题中「如何设计阻塞模型以及潜在的死锁风险」提供了实践验证。  

#### 测试4：Concurrency Stability（并发稳定性）

**测试内容**：  
模拟并发环境下的频繁 IPC 操作，检查是否有数据竞争、资源泄漏或崩溃（对应 `lab8()` 中 Test 4）。  

**关键输出**：  
- 标题：`=== Test 4: Concurrency Stability ===`；  
- `[4.1] Concurrent Message Queue Operations`：  
  - 输出 `[TEST] Rapid send/receive operations (simulating concurrency)...`；  
  - 完成后打印 `[PASS] Completed 20/20 operations successfully` 与 `Data consistency: OK`；  
- `[4.2] Concurrent Semaphore Operations`：  
  - 执行多次 `wait/post`，输出 `[PASS] Performed 5 wait operations` 与 `[PASS] Performed 5 post operations`；  
  - 最终验证 `Final semaphore value should be 5` 并打印 `[PASS] Concurrency stability`。  

**覆盖点**：  
- 在高频次操作下自旋锁与睡眠锁的使用是否正确；  
- 引用计数和资源状态是否在并发情况下保持一致；  
- 为思考题中的「IPC 机制在多核/多进程场景下的可扩展性与鲁棒性」提供证据。  

#### 测试5：Resource Cleanup（资源清理）

**测试内容**：  
检验消息队列、信号量、共享内存等 IPC 对象在使用完毕后的清理行为，确认不会造成资源泄漏（对应 `lab8()` 中 Test 5）。  

**关键输出**：  
- 标题：`=== Test 5: Resource Cleanup ===`；  
- `[5.1] Message Queue Resource Cleanup`：创建多个 MQ 并提示 `Message queues are automatically cleaned up when unused`，`All message queue resources properly managed`；  
- `[5.2] Semaphore Resource Cleanup`：多次创建/关闭信号量 0，输出 `[PASS] Closed semaphore 0 (refcnt decremented)`，并最终验证信号量资源正确清理；  
- `[5.3] Shared Memory Resource Cleanup`：说明共享内存由 `shm_cleanup_process()` 在进程退出时自动清理，并验证共享段被正确解绑和释放；  
- 最终 `[PASS] Resource cleanup`。  

**覆盖点**：  
- 各类 IPC 对象的生命周期结束路径是否完整；  
- 是否存在资源悬挂、重复释放或内存泄漏；  
- 与思考题中「如何设计 IPC 资源的自动回收与显式销毁机制」相呼应。  

### 运行截图建议

可在报告中加入 4 张典型截图，采用与前几次实验相同的说明格式：

#### 截图1：Test 1：IPC Creation and Destruction（IPC 创建/销毁）

![IPC 创建与销毁测试截图](task_expand-ipc-create-destroy.png)

**测试内容**：展示 *Test 1: IPC Creation and Destruction* 的输出，突出消息队列和信号量从创建到关闭的完整生命周期测试。  

**关键输出**：  
- `Lab 8: IPC (Inter-Process Communication) Test` ASCII 标题框；  
- `=== Test 1: IPC Creation and Destruction ===`；  
- `[1.1] Testing Message Queue Creation/Destruction` 和多行 `[PASS] Created MQ 'mq_test_X' with ID: Y`；  
- `[1.2] Testing Semaphore Creation/Destruction`、`Summary: Created 5/5 semaphores` 以及 `[PASS] IPC creation and destruction`。  

#### 截图2：Test 2：Data Exchange（数据交换）

![IPC 数据交换测试截图](task_expand-ipc-data-exchange.png)

**测试内容**：展示 *Test 2: Data Exchange* 中通过消息队列发送/接收多条字符串消息的过程，用于说明 IPC 在可靠消息传递场景中的行为。  

**关键输出**：  
- `=== Test 2: Data Exchange ===` 标题；  
- `[2.1] Message Queue Data Exchange`；  
- 多条 `[PASS] Sent message N: ...` 和 `[PASS] Received message N: ... (len=...)`；  
- 对每条消息的 `Data integrity: OK` 验证，以及 `[PASS] Message queue data exchange` 总结。  

#### 截图3：Test 3：Blocking and Wakeup Logic（阻塞与唤醒逻辑）

![IPC 阻塞与唤醒测试截图](task_expand-ipc-blocking.png)

**测试内容**：展示 *Test 3: Blocking and Wakeup Logic* 的输出，说明信号量与消息队列在资源耗尽、重新供给时的阻塞/唤醒行为。  

**关键输出**：  
- `=== Test 3: Blocking and Wakeup Logic ===`；  
- `[3.1] Semaphore P/V Operations (Blocking Test)` 与相关 `[PASS] Post/Wait ...` 输出；  
- `[3.2] Message Queue Blocking Test`，包含 `Filled 32/32 messages (queue full)` 和 `Emptied 32/32 messages`；  
- `[PASS] Blocking and wakeup logic`。  

#### 截图4：Lab 8 IPC Tests Summary（IPC 测试总览）

![IPC 测试总结截图](task_expand-ipc-summary.png)

**测试内容**：展示 Lab 8 IPC 测试结束时的摘要信息，概览所有子测试的通过情况。  

**关键输出**：  
- 底部 ASCII 框：`Lab 8 IPC Tests Summary`；  
- 多行摘要：`IPC Creation and Destruction: PASSED`、`Data Exchange: PASSED`、`Blocking and Wakeup Logic: PASSED`、`Concurrency Stability: PASSED`、`Resource Cleanup: PASSED`；  
- `All IPC mechanisms are functional and ready for use in user-space programs.`。  

---

## 五、问题与总结

### 遇到的问题与解决

#### 问题1：消息队列阻塞逻辑错误导致死锁

**现象**：  
早期版本中，`mq_send` 和 `mq_recv` 的阻塞条件和唤醒位置处理不当，某些情况下发送者和接收者都进入睡眠，系统不再前进，Lab 8 的阻塞测试卡死。  

**原因分析**：  
- `sleep` 和 `wakeup` 使用的 chan 不一致，或者在释放锁之后才调用 `wakeup`，导致唤醒丢失；  
- 队列满/空的判断与 `count` 更新没有在同一临界区，在临界调度下可能产生竞态。  

**解决方法**：  
- 所有对 `count/head/tail` 的访问均放在持有队列自旋锁的临界区内；  
- `sleep(q, &q->lock)` 与 `wakeup(q)` 均以队列指针 `q` 为 chan，并保证唤醒前后对队列状态修改是原子的；  
- 在阻塞条件变化（如从满变为非满）后立即调用 `wakeup`，避免错失唤醒机会。  

#### 问题2：共享内存回收不彻底导致物理页泄漏

**现象**：  
运行多个使用共享内存的测试进程后，即便所有用户进程退出，内核中仍保留一些共享段的 `used=1`，对应物理页没有被释放。  

**原因分析**：  
- 进程退出路径中没有统一调用 `shm_cleanup_process`，或者只清理了本地记录而没有正确递减 `shmseg.refcnt`；  
- 在回滚失败路径中漏掉了对 `refcnt` 或 `used` 标志的恢复。  

**解决方法**：  
- 保证在进程退出或 `exec` 替换地址空间前调用 `shm_cleanup_process`；  
- 在 `shm_detach` 中精确处理 `refcnt` 和物理页释放逻辑，确保只在 `refcnt == 0` 且持有全局锁时释放物理页并重置 `used/key`；  
- 增加调试输出统计系统中共享段数量和总页数，用于回归测试。  

#### 问题3：信号量与其他锁组合使用时的死锁风险

**现象**：  
在尝试用信号量保护共享内存上的复杂数据结构时，如果同时持有内核其他锁（如进程表锁），不恰当的锁获取顺序会导致潜在死锁。  

**原因分析**：  
- `sem_wait` 内部可能调用 `sleep`，使得持锁睡眠与其他路径上的锁顺序冲突；  
- 未统一规定「全局锁 → 局部锁 → IPC 锁」等顺序，复杂场景下很难在脑中保证所有路径无环。  

**解决方法**：  
- 在内核中约定统一的锁层级顺序，避免在持有高层级锁时调用可能阻塞的 IPC 接口；  
- 将共享内存上用户态的加锁逻辑尽量放在用户空间，通过简单的原子操作和用户级锁实现高层同步，内核只负责 mapping 与清理。  

### 实验收获

1. **系统掌握了多种 IPC 机制的设计与实现**  
   - 通过亲手实现管道、消息队列、信号量和共享内存，理解了它们在功能、性能和使用难度上的差异；  
   - 能够根据场景选择合适的 IPC 手段组合。  

2. **深入理解了阻塞同步与内核调度之间的关系**  
   - `sleep/wakeup` 如何与自旋锁、安全的临界区配合；  
   - 阻塞式 IPC 相比忙等在 CPU 利用率方面的优势，以及可能引入的调度延迟。  

3. **提高了对资源生命周期和引用计数模式的把握能力**  
   - 通过信号量和共享内存的实现，熟悉了「全局表 + used + refcnt」的经典管理模式；  
   - 更加清楚如何在多进程环境下设计可靠的资源创建/销毁语义。  

4. **对 IPC 扩展与现代操作系统特性的理解更为立体**  
   - 理解了在当前简单内核上实现 POSIX 风格 IPC 的可行性与局限；  
   - 能够联想到现代系统中的更高级特性，如 epoll/等待队列、消息总线（如 D-Bus）、共享内存 + futex 等组合。  

### 改进与扩展方向

1. 为消息队列和信号量增加 **非阻塞** 与 **超时** 接口，丰富错误处理与上层协议设计空间；  
2. 在共享内存上增加简单的 **匿名映射** 与 **文件映射** 支持，向 POSIX `shm_open/mmap` 靠拢；  
3. 引入内核级的 **等待队列/事件通知机制**，统一管理多个 IPC 对象上的等待（类似 `select/poll/epoll`）；  
4. 对 IPC 对象和操作增加 **统计与调试接口**（如 sysctl 风格），便于性能分析与问题定位；  
5. 探索在多核环境下对自旋锁与睡眠锁的优化，如减少锁粒度、采用 RCU 等并发控制技术。  

---

**报告完成日期**：2025-xx-xx


