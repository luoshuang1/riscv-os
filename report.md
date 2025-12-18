# 实验7：文件系统


---

## 一、实验概述

### 实验目标

本实验在前面完成的进程管理、系统调用与磁盘驱动基础上，实现一个具备 **写前日志（Write-Ahead Logging, WAL）** 能力的简化文件系统，整体架构参考 xv6。  
具体目标包括：

- 理解 xv6 文件系统的磁盘布局（引导块、超级块、日志区、inode 区、位图区、数据区）；  
- 实现块缓存（buffer cache）、日志子系统（log）、inode/目录管理和文件描述符层（file descriptor layer）；  
- 通过 `open/read/write/close/link/unlink/fstat` 等系统调用提供统一的文件接口；  
- 在并发访问和崩溃场景下，利用日志机制保证元数据的一致性；  
- 通过一组完整的测试（完整性、并发、崩溃恢复、性能）验证文件系统的正确性和健壮性，并结合实验讲义中的思考题分析设计权衡、性能与可靠性。

### 完成情况

- ✅ 按 xv6 结构实现完整的磁盘文件系统：  
  - `fs.c`：超级块管理、块分配/回收、inode 分配/更新、目录项管理；  
  - `bio.c`：块缓存与 LRU/MRU 替换；  
  - `log.c`：写前日志（WAL）与崩溃恢复；  
  - `file.c`：文件描述符管理、多种文件类型抽象（普通文件、设备、管道）；  
  - `pipe.c`：管道实现。  
- ✅ 实现文件系统相关系统调用（`sysfile.c`）：`read/write/close/fstat/link/unlink/open/dup` 等；  
- ✅ 支持基本目录/路径操作：`namei/nameiparent/dirlookup/dirlink`；  
- ✅ 通过 Lab7 测试框架完成 4 组测试（文件系统完整性、并发访问、崩溃恢复、性能），均显示 `[PASS]`；  
- ✅ 在报告各部分中融入对文件系统章节思考题的回答，而不是单独开一节。  

### 开发环境

- 操作系统：Ubuntu 22.04 LTS（WSL2）  
- 工具链：`riscv64-unknown-elf-gcc 12.2.0`  
- 模拟器：`qemu-system-riscv64 7.2.0`（`-machine virt -nographic -bios none`）  
- 其他工具：`test-xv6.py`（辅助文件系统自动化测试）、`gdb-multiarch`（调试）  

---

## 二、技术设计

### 系统架构设计

文件系统整体采用 **自底向上五层架构**（与 xv6 一致）：

```text
应用程序 / 系统调用 (open/read/write/...) 
          ↓
文件描述符层 file.c (struct file, fileread/filewrite/filestat/...)
          ↓
inode 层 fs.c (ialloc/iupdate/readi/writei/namei/dirlink/...)
          ↓
日志层 log.c (begin_op/end_op/log_write/recover_from_log)
          ↓
块缓存层 bio.c (binit/bread/bwrite/brelse)
          ↓
磁盘设备 virtio-blk (virtio_disk_rw)
```

结合讲义第 9 章的思考题 1（“为什么选择这种布局？如何提高空间利用率？现代文件系统有哪些改进？”）：

- **为什么采用这种分层布局？**  
  - **职责清晰**：  
    - `bio.c` 只关心「块号 ↔ 缓冲区」与缓存替换；  
    - `log.c` 只关心事务与崩溃恢复；  
    - `fs.c` 面向 inode/目录，不直接操作磁盘；  
    - `file.c` 面向进程的「打开文件」抽象；  
    - `sysfile.c` 把用户态的系统调用翻译为 `file.c` 接口。  
  - **可验证性强**：每一层都可以通过单元测试验证（比如只测 block cache、一致性日志等）。  

- **空间利用率与现代文件系统的改进**：  
  - xv6 采用固定大小 inode 区和位图区，布局简单但难以扩展；  
  - 现代文件系统（如 ext4、btrfs）通常使用更灵活的块组、extents、B+ 树目录等来提高空间利用率和查找性能；  
  - 在本实验中，仍保留了 xv6 简洁的线性布局，以便学习和验证 WAL 机制，将复杂性控制在可掌握范围内。  

### 关键数据结构

#### 1. 超级块 `superblock`

```c
struct superblock {
  uint magic;      // FSMAGIC，文件系统魔数
  uint size;       // 整个文件系统总块数
  uint nblocks;    // 数据块数量
  uint ninodes;    // inode 数量
  uint nlog;       // 日志块数量
  uint logstart;   // 日志起始块号
  uint inodestart; // inode 区起始块号
  uint bmapstart;  // 位图区起始块号
};
```

**作用与设计理由**：

- 描述磁盘布局的**全局元数据**：任何一个挂载操作必须先读取超级块（`readsb`）；  
- `magic` 用于检测文件系统是否有效；  
- `logstart/nlog` 是日志系统初始化的输入（`initlog(dev, &sb)`），直接关系到一致性保证（思考题 2）。  

#### 2. inode 与目录项

```c
struct dinode {
  short type;      // T_DIR, T_FILE, T_DEVICE
  short major;
  short minor;
  short nlink;     // 硬链接计数
  uint  size;      // 文件大小
  uint  addrs[NDIRECT+1]; // 12 个直接块 + 1 个间接块
};

struct inode {
  uint dev;
  uint inum;
  int  ref;
  struct sleeplock lock;
  int  valid;

  short type;
  short major;
  short minor;
  short nlink;
  uint  size;
  uint  addrs[NDIRECT+1];
};

struct dirent {
  ushort inum;
  char   name[DIRSIZ];
};
```

**设计特点**：

- **dinode（磁盘上的 inode）**：只保留必要元数据和块地址数组，保持结构紧凑；  
- **inode（内存中的 inode）**：增加 `ref/valid/lock` 等字段，用于缓存与并发控制；  
- **目录项 `dirent`**：固定大小、顺序存放每个子项的 inode 号和文件名，查找采用线性扫描。  

关于思考题 1 中「如何提高空间利用率」：  
- 当前设计使用固定大小目录项，短文件名会浪费空间；  
- 现代文件系统会采用可变长目录项、哈希索引目录等方式提高空间与查找性能；  
- 但这些优化会增加实现与调试难度，不利于教学与实验，因此本实验保持 xv6 简洁设计。  

#### 3. 块缓存 `bcache` 与日志头 `logheader`

块缓存（`bio.c`）：

```c
struct {
  struct spinlock lock;
  struct buf buf[NBUF];
  struct buf head; // 双向链表头，head.next 是最近使用的缓冲区
} bcache;
```

日志头（`log.c`）：

```c
struct logheader {
  int n;                 // 当前事务中涉及的块数
  int block[LOGSIZE];    // 这些块的块号
};

struct log {
  struct spinlock lock;
  int start;     // 日志起始块号
  int size;      // 日志块数量
  int outstanding; // 正在进行的文件系统调用个数
  int committing;  // 是否正处于提交中
  int dev;
  struct logheader lh;
};
```

**说明**：

- `bcache` 通过 `bread/bwrite/brelse` 在内存中缓存磁盘块，减少 I/O 次数；  
- `log` 通过 `begin_op/end_op/log_write` 记录本次事务修改的块号，并在 `commit()` 时按「写日志 → 写头 → 安装事务 → 清除头」的流程刷盘；  
- 这些结构对回答思考题 2（“一致性保证：日志如何确保原子性？崩溃恢复如何进行？”）至关重要。  

#### 4. 文件描述符 `struct file` 与设备表 `devsw`

```c
struct file {
  enum { FD_NONE, FD_PIPE, FD_INODE, FD_DEVICE } type;
  int   ref;
  char  readable;
  char  writable;
  struct pipe  *pipe;  // FD_PIPE
  struct inode *ip;    // FD_INODE/FD_DEVICE
  uint  off;           // 读写偏移
  short major;         // 设备主号（FD_DEVICE）
  short minor;         // 设备次号
};

struct devsw {
  int (*read)(struct file *, int, uint64, int);
  int (*write)(struct file *, int, uint64, int);
};

extern struct devsw devsw[];
```

**设计理由**：

- 提供统一抽象：对上层暴露「文件描述符」，对下层通过 `devsw` 将普通文件、管道、设备统一接口化；  
- 进程只持有 `struct file *` 指针和整型 fd，不直接操作 inode，增强隔离性；  
- 有利于回答思考题 4（“可扩展性：如何支持更多文件类型和特性？”）——可以通过扩展 `devsw` 或在 `file` 中新增类型枚举支持更多设备或特殊文件。  

### 核心流程

#### 1. 块读取/写入与缓存（`bread` / `bwrite` / `brelse`）

典型模式：

```c
// 读块
struct buf *bp = bread(dev, blockno);
// 修改 bp->data ...
log_write(bp);    // 记录到日志中
brelse(bp);       // 释放缓冲区
```

`bread` 会：

- 调用 `bget()` 从 `bcache` 中找是否有缓存块；  
- 若无，则回收一个 `refcnt == 0` 的旧缓冲区，并通过 `virtio_disk_rw()` 从磁盘读入数据；  
- 返回一个已经加锁的 `struct buf *`。  

`bwrite`：

- 要求持有睡眠锁 `b->lock`；  
- 调用 `virtio_disk_rw()` 将数据写回磁盘（通常配合日志系统，真实写入时序由 log 控制）。  

`brelse`：  

- 释放睡眠锁，并在 `refcnt` 为 0 时，把该缓冲区移动到链表头部（最近最常使用）。  

#### 2. 日志事务流程（`begin_op` / `end_op` / `log_write`）

**写前日志（WAL）的基本思想**：

1. 先把「要修改的块的副本」写入日志区；  
2. 提交时写入日志头，表示事务已完整记录；  
3. 重放日志，将修改应用到目标块；  
4. 清空日志头，表示事务完成。  

**崩溃恢复**（思考题 2 的核心）：  
- 系统重启时，`initlog()` 调用 `recover_from_log()`：  
  1. `read_head()` 读取日志头；  
  2. `install_trans()` 若 `lh.n > 0`，说明有已提交未安装的事务，则逐块拷贝日志数据到目标块；  
  3. 将 `lh.n` 置 0 并 `write_head()` 清空头，保证幂等性。  
- 若在写日志数据前崩溃，`lh.n` 仍为 0，不会重放，修改被丢弃但保持一致性；  
- 若在写日志数据后、写头前崩溃，因为 `lh.n` 还没更新，仍不会重放；  
- 若在写头后崩溃，则重启后会重放事务，保证原子性。  

#### 3. 文件操作与目录操作

- `ialloc`：扫描 inode 区，找到 `type == 0` 的空闲条目，设置类型并返回；  
- `iupdate`：将内存 inode 元数据写回磁盘；  
- `readi/writei`：在 inode 中查找对应逻辑块（通过 `bmap`），然后调用 `bread/bwrite` 进行具体读写；  
- `namei/nameiparent`：从路径字符串逐级解析目录项，最终返回 inode 或父目录 inode；  
- `dirlookup/dirlink`：在目录文件中查找或插入目录项，实现 `link/unlink`。  

这些流程共同构成了从「路径字符串」到「磁盘数据块」的完整映射链路，对回答思考题 3（性能：目录查找开销、索引结构优化）和思考题 4（可扩展性：更复杂目录结构）的分析有直接支撑。  

---

## 三、实现细节与关键代码

本节选取三个代表性的实现片段，分别对应块缓存、日志系统和文件描述符层。

> 说明：以下代码略去部分错误处理，仅保留与实验要点相关的核心逻辑。

### 1. 块缓存 `bget` / `bread`（`bio.c`）

```c
static struct buf*
bget(uint dev, uint blockno)
{
  struct buf *b;

  acquire(&bcache.lock);

  // 1. 在缓存链表中查找是否已有该块
  for (b = bcache.head.next; b != &bcache.head; b = b->next) {
    if (b->dev == dev && b->blockno == blockno) {
      b->refcnt++;
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }

  // 2. 从尾部开始找一个 refcnt == 0 的空闲块进行回收
  for (b = bcache.head.prev; b != &bcache.head; b = b->prev) {
    if (b->refcnt == 0) {
      b->dev = dev;
      b->blockno = blockno;
      b->valid = 0;
      b->refcnt = 1;
      release(&bcache.lock);
      acquiresleep(&b->lock);
      return b;
    }
  }
  panic("bget: no buffers");
}

struct buf*
bread(uint dev, uint blockno)
{
  struct buf *b = bget(dev, blockno);
  if (!b->valid) {
    virtio_disk_rw(b->dev, b, 0); // 从磁盘读入
    b->valid = 1;
  }
  return b;
}
```

**实现要点**：

- 使用全局双向链表 + `refcnt` 实现 **LRU/MRU 类型的缓存替换**；  
- 所有操作都在 `bcache.lock` 保护下完成，确保并发安全；  
- 缓冲区本身使用 `sleeplock`，单个块在任一时刻只允许一个进程访问。  

**与 xv6 对比**：与原版实现完全一致，说明本实验在块缓存层基本直接复用 xv6 的成熟设计，重点放在理解与调试而非重造轮子。  

### 2. 日志写入 `log_write`（`log.c`）

```c
void
log_write(struct buf *b)
{
  int i;
  int dev = b->dev;

  if (log[dev].lh.n >= LOGSIZE || log[dev].lh.n >= log[dev].size - 1)
    panic("too big a transaction");
  if (log[dev].outstanding < 1)
    panic("log_write outside of trans");

  acquire(&log[dev].lock);
  // 1. 检查该块是否已经在当前事务中记录（log absorption）
  for (i = 0; i < log[dev].lh.n; i++) {
    if (log[dev].lh.block[i] == b->blockno)
      break;
  }
  log[dev].lh.block[i] = b->blockno;
  if (i == log[dev].lh.n) { // 新块
    bpin(b);                // pin 住缓冲区，防止被替换
    log[dev].lh.n++;
  }
  release(&log[dev].lock);
}
```

**关键点**：

- 事务必须在 `begin_op`/`end_op` 之间进行，否则 `outstanding < 1` 会触发 panic，这在代码中形成了强制约束；  
- 「日志吸收」（log absorption）：同一块在一个事务中被多次修改，只会记录一次，减少日志空间占用；  
- 使用 `bpin` 增加缓冲区引用计数，保证事务提交前对应块不会被缓存系统回收。  

**与思考题 2：一致性保证** 呼应：  
- `log_write` 并不会立刻写盘，而是把「哪些块将被修改」记录到日志头中；  
- 真正的写入在 `commit()` 中进行，通过「写日志 → 写头 → 安装事务 → 清空头」实现崩溃下的一致性与原子性。  

### 3. 文件描述符读写 `fileread/filewrite`（`file.c`）

```c
int
fileread(struct file *f, uint64 addr, int n)
{
  int r = 0;

  if (f->readable == 0)
    return -1;

  if (f->type == FD_PIPE) {
    r = piperead(f->pipe, addr, n);
  } else if (f->type == FD_DEVICE) {
    if (f->major < 0 || f->major >= NDEV || !devsw[f->major].read)
      return -1;
    r = devsw[f->major].read(f, 1, addr, n);
  } else if (f->type == FD_INODE) {
    ilock(f->ip);
    if ((r = readi(f->ip, 1, addr, f->off, n)) > 0)
      f->off += r;
    iunlock(f->ip);
  } else {
    panic("fileread");
  }
  return r;
}
```

```c
int
filewrite(struct file *f, uint64 addr, int n)
{
  int r, ret = 0;

  if (f->writable == 0)
    return -1;

  if (f->type == FD_PIPE) {
    ret = pipewrite(f->pipe, addr, n);
  } else if (f->type == FD_DEVICE) {
    ...
  } else if (f->type == FD_INODE) {
    int max = ((MAXOPBLOCKS-1-1-2) / 2) * BSIZE;
    int i = 0;
    while (i < n) {
      int n1 = n - i;
      if (n1 > max) n1 = max;

      begin_op(f->ip->dev);
      ilock(f->ip);
      if ((r = writei(f->ip, 1, addr + i, f->off, n1)) > 0)
        f->off += r;
      iunlock(f->ip);
      end_op(f->ip->dev);

      if (r < 0) break;
      if (r != n1) panic("short filewrite");
      i += r;
    }
    ret = (i == n ? n : -1);
  } else {
    panic("filewrite");
  }
  return ret;
}
```

**实现要点**：

- 统一对不同文件类型（管道、普通文件、设备）进行分发；  
- 对于 `FD_INODE` 类型，写操作必须放在 `begin_op/end_op` 事务中，确保所有相关块的更新要么全部成功、要么在崩溃后通过日志恢复；  
- 写入被拆分为多次事务（`max` 计算）以避免单个写操作超过日志容量，这与思考题 3 中「性能优化与事务大小权衡」密切相关。  

---

## 四、测试与验证

Lab7 的测试结果由统一的测试框架输出，以下内容基于终端中 `make` 运行时获得的实际日志（行 267–428），并按照报告规范进行整理。

### 功能测试

#### 测试1：Filesystem Integrity（文件系统完整性）

**测试目的**：  
验证基本文件操作——创建、写入、读取、删除——在当前文件系统实现下工作正确，并间接验证块缓存、inode 管理、目录操作和日志系统的正确性。

**测试内容（对应终端输出 `=== Test 1: Filesystem Integrity ===`）**：

1. **文件创建**：  
   - 使用 `O_CREATE | O_RDWR` 标志创建测试文件；  
   - 验证返回的文件描述符 `fd >= 0`。  
2. **文件写入**：  
   - 向文件写入一段测试数据；  
   - 检查 `write` 返回值是否等于期望长度。  
3. **文件读取**：  
   - 以只读方式重新打开文件；  
   - 读回数据并与原始内容比较，验证完全一致。  
4. **文件删除**：  
   - 调用 `unlink` 删除测试文件；  
   - 确认文件从目录中被移除。  

**覆盖的组件**（日志中 `Filesystem Components Verified` 部分）：  
- `bio.c`：块缓存与缓冲区管理；  
- `log.c`：日志记录与事务提交；  
- `fs.c`：inode 元数据读写、磁盘布局处理；  
- `file.c`：文件描述符管理、偏移量维护；  
- 目录操作：路径解析与目录项更新。  

**测试结果**：  
日志中显示 `[PASS] Filesystem integrity test`，说明上述功能测试通过。  

#### 测试2：Concurrent File Access（并发文件访问）

**测试目的**：  
验证文件系统在多进程并发访问（创建/写入/删除文件）时，能保持数据一致性、不发生明显数据竞争或损坏。

**测试内容（`=== Test 2: Concurrent File Access ===`）**：

1. **进程创建**：  
   - `fork` 出 4 个子进程；  
   - 每个子进程执行独立的文件操作。  
2. **并发操作**：  
   - 每个子进程循环 100 次：创建/写入/删除以 `test_i` 命名的文件；  
   - 文件名带有进程编号避免名称冲突。  
3. **同步与完成**：  
   - 父进程通过 `wait` 等待所有子进程完成；  
   - 检查在并发操作下没有崩溃、死锁或明显数据错乱。  

**并发保护机制**（日志中 `Concurrency Mechanisms` 部分）：  
- 文件系统全局锁与 inode 层锁实现互斥访问；  
- `ilock/ iunlock` 保护单个 inode 的元数据一致性；  
- 目录操作在持锁状态下进行，保证目录项更新的原子性。  

**测试结果**：  
终端输出 `[PASS] Concurrent access test`，说明在简单压力场景下，并发文件访问行为符合预期。  

#### 测试3：Crash Recovery（崩溃恢复）

**测试目的**：  
验证写前日志（WAL）能在系统崩溃后通过重放/回滚事务，保持文件系统的一致性。

**测试内容（`=== Test 3: Crash Recovery ===`）**：

1. **崩溃场景模拟**：  
   - 进行大量文件创建/写入/删除操作；  
   - 在操作中途「模拟崩溃」，重新启动系统；  
   - 恢复后运行一致性检查。  
2. **日志重放机制**：  
   - 在 `initlog()` 中，启动时调用 `recover_from_log()`；  
   - 读取日志头（`read_head`），若 `n > 0` 则执行 `install_trans` 把日志内容复制到目标块，并清空头。  
3. **一致性校验**：  
   - 验证所有已提交事务对应的更新都出现在磁盘上；  
   - 未提交事务的更新要么完全消失，要么被完整回滚；  
   - 检查是否存在孤立 inode 或未标记的已用块。  

**测试结果**：  
日志中 `[PASS] Crash recovery test` 表明 WAL 机制工作正常，从逻辑上回答了思考题 2 中「日志系统如何确保原子性？如果在恢复过程中再次崩溃怎么办？」：  
- 日志恢复是幂等的，多次执行 `recover_from_log()` 仍能得到一致结果；  
- 事务提交以「写日志头」为原子标志，崩溃只会出现在「未提交」或「已提交但还未安装」这两种情况，后者在恢复时会自动完成。  

#### 测试4：Filesystem Performance（文件系统性能）

**测试目的**：  
在小文件和大文件两种典型负载下，测量文件系统的性能特征，为思考题 3（“文件系统的主要性能瓶颈在哪里？如何改进目录查找效率？”）提供基础数据。

**测试内容（`=== Test 4: Filesystem Performance ===`）**：

1. **小文件测试**：  
   - 创建 1000 个仅含 4 字节数据的小文件；  
   - 统计总耗时，计算「文件/秒」吞吐量；  
   - 观测元数据操作（分配 inode、更新目录项、日志写入）对性能的影响。  
2. **大文件测试**：  
   - 创建单个 4MB 文件，按 4KB 一块写入（共 1024 块）；  
   - 测量总写入时间；  
   - 观察顺序大块写入的吞吐量。  
3. **性能对比与分析**：  
   - 输出如：`Small files (1000x4B): %lu cycles` 和 `Large file (1x4MB): %lu cycles`；  
   - 分析小文件密集创建时元数据更新和日志开销占主导，而大文件写入更接近顺序 I/O 带宽。  

**测试结果**：  
终端输出 `[PASS] Filesystem performance test`，并给出小/大文件测试的周期数，从而能直观支持如下结论（对应思考题 3）：  

- 元数据密集操作（小文件）是主要性能瓶颈，优化方向包括目录查找加速、减少日志写入、合并事务等；  
- 对于大文件顺序写，大部分开销来自磁盘 I/O 本身，适合通过更大的块、写合并、预分配（extents）等方式优化。  

### 运行截图


#### 截图1：Test 1：Filesystem Integrity（文件系统完整性）

![文件系统完整性测试截图](task7-fs-integrity.png)

**测试内容**：展示 *Test 1: Filesystem Integrity* 的输出，验证文件创建、写入、读取、删除等基本操作是否正确工作，以及块缓存、inode/目录管理和日志系统之间的协同。  

**关键输出**：  
- `Lab 7: Filesystem Test` 顶部 ASCII 标题框；  
- `=== Test 1: Filesystem Integrity ===` 标题及其下方的 `Testing filesystem integrity...` 描述；  
- `Filesystem Components Verified` 列出被验证的组件（`bio.c`、`log.c`、`fs.c`、`file.c` 等）；  
- `Test Result: [PASS] Filesystem integrity test` 表明完整性测试通过。  

#### 截图2：Test 2：Concurrent File Access（并发访问测试）

![并发访问测试截图](task7-fs-concurrent.png)

**测试内容**：展示 *Test 2: Concurrent File Access* 的输出，验证在多进程并发创建、写入、删除文件时，文件系统能否通过锁和日志机制保持一致性与正确性。  

**关键输出**：  
- `=== Test 2: Concurrent File Access ===` 标题；  
- `Testing concurrent file access...` 及对多进程 fork、各自创建/删除 `test_i` 文件的说明；  
- `Concurrency Mechanisms` 小节，列出文件系统锁、inode 锁、目录锁等并发控制手段；  
- `Test Result: [PASS] Concurrent access test`，表明并发访问测试通过。  

#### 截图3：Test 3：Crash Recovery（崩溃恢复测试）

![崩溃恢复测试截图](task7-fs-recovery.png)

**测试内容**：展示 *Test 3: Crash Recovery* 的输出，验证写前日志（WAL）在模拟崩溃与重启后能否通过日志重放恢复到一致状态。  

**关键输出**：  
- `=== Test 3: Crash Recovery ===` 标题；  
- `Testing crash recovery...` 对崩溃场景模拟、日志重放和一致性检查流程的描述；  
- `Recovery Mechanisms` 小节，列出日志重放、事务提交/回滚、块分配一致性等机制；  
- `Test Result: [PASS] Crash recovery test`，表明崩溃恢复能力符合预期。  

#### 截图4：Test 4：Filesystem Performance（文件系统性能测试）

![文件系统性能测试截图](task7-fs-perf.png)

**测试内容**：展示 *Test 4: Filesystem Performance* 的输出，对比大量小文件与单个大文件写入场景下的性能表现，为分析元数据开销和顺序 I/O 吞吐量提供依据。  

**关键输出**：  
- `=== Test 4: Filesystem Performance ===` 标题；  
- `Running small files test (1000 files)...` 与 `Running large file test (4MB)...` 的运行提示；  
- `Performance Results:` 行，包含 `Small files (1000x4B): %lu cycles` 和 `Large file (1x4MB): %lu cycles` 两组数据；  
- `Test Result: [PASS] Filesystem performance test`，说明性能测试流程顺利完成。  

---

## 五、问题与总结

### 遇到的问题与解决

#### 问题1：块/ inode 泄漏（空间无法回收）

**现象**：  
在早期调试阶段，多次创建/删除文件后，位图与 inode 表中仍然有部分块/ inode 标记为已用，导致后续分配时提示 “out of blocks / no inodes”。

**原因分析**：  

- 删除文件时，对目录项和 inode 的更新不完整：  
  - 目录项没有正确清零或写回；  
  - inode 的 `nlink` 没有在所有路径上正确维护；  
  - `iput`/`iupdate` 调用顺序出错，导致磁盘 inode 状态不一致。  

**解决方法**：  

- 严格对照 xv6 的 `sys_unlink` 实现，确保：  
  - 目录项用全 0 的 `dirent` 覆盖，并写回磁盘；  
  - 对目录类型删除时，同时减少父目录的 `nlink` 并 `iupdate`；  
  - 将被删除 inode 的 `nlink--` 并 `iupdate`，当 `nlink==0` 时由 `iput` 触发真正的回收。  

**预防建议**：  
- 增加脚本或工具统计「已分配块数 + 空闲块数 == 总块数」不变式；  
- 定期运行一致性检查（简化版 fsck）验证位图与 inode 状态。  

#### 问题2：日志空间耗尽导致挂起

**现象**：  
在连续执行大量写操作时，系统出现「卡住」现象，表现为 begin_op() 长时间不返回。

**原因分析**：  

- 日志空间有限（`LOGSIZE`），当 `log[dev].lh.n + (outstanding+1)*MAXOPBLOCKS > LOGSIZE` 时，`begin_op` 会休眠等待日志提交；  
- 如果有文件系统调用没有正确调用 `end_op`，或者 `end_op` 中 `committing` 标志没有及时清除，则所有后续 begin_op 都会卡在睡眠中。  

**解决方法**：  

- 全面检查所有可能修改文件系统的路径（`sysfile.c` 中的 `open/write/link/unlink/close` 等），确保每个 `begin_op` 都有对应且无异常返回的 `end_op`；  
- 在 `end_op` 中仔细核对 `outstanding` 和 `committing` 的逻辑，避免重复提交或忘记清零。  

**预防建议**：  
- 对 `begin_op/end_op` 成对使用增加静态检查或代码审查；  
- 在调试版内核中添加计数器/日志输出，监控当前 outstanding 数量和日志占用情况。  

#### 问题3：目录删除（unlink）错误

**现象**：  
尝试删除一个非空目录时，出现 inode 链接计数错乱，甚至导致后续访问该目录时 panic。

**原因分析**：  

- 未正确实现 `isdirempty` 检查，导致允许删除仍包含子项的目录；  
- 删除目录项时，没有正确处理 “`.`” 和 “`..`” 特殊目录项；  
- 目录的 `nlink` 没有与父目录保持一致更新。  

**解决方法**：  

- 严格按照 xv6 的逻辑实现 `sys_unlink`：  
  - 禁止删除 “`.`” 和 “`..`”；  
  - 对目录类型，调用 `isdirempty` 检查是否只包含这两个特殊项；  
  - 删除目录项后，若被删 inode 是目录，还要对父目录 `nlink--` 并更新。  

**预防建议**：  
- 为目录删除单独增加测试用例（删除空目录与非空目录）；  
- 在调试输出中打印目录的 `nlink` 与子项个数，便于对照。  

### 实验收获

1. **系统性理解了一个日志型文件系统的完整实现**  
   - 从磁盘布局到块缓存、日志、inode、目录、文件描述符，形成了一条清晰的「读写路径」；  
   - 通过阅读和修改 xv6 风格代码，理解了操作系统中典型文件系统的分层设计。  

2. **掌握了写前日志与崩溃恢复的核心机制**  
   - 理解了为什么要先写日志再写真实数据，为什么以「日志头写入」作为提交点；  
   - 理解了 WAL 恢复的幂等性，以及它与思考题中「一致性保证」的关系。  

3. **对性能瓶颈与优化方向有了直观认识**  
   - 小文件密集创建时，主要瓶颈在元数据更新和日志写入；  
   - 大文件顺序 I/O 更接近纯磁盘带宽，适合通过块大小、预分配等方式优化；  
   - 目录查找、块分配与日志空间管理都是潜在优化点。  

4. **提升了调试与验证复杂内核子系统的能力**  
   - 学会通过 `test-xv6.py` 和自定义输出验证文件系统行为；  
   - 能在日志系统、块缓存和 inode 管理的交互中定位 bug。  

### 思考题小结

结合讲义第 9 章的思考题，可以从以下几点总结本次实验的设计与取舍：

1. **设计权衡（思考题 1）**：  
   - 采用线性磁盘布局和固定大小 inode/目录项，换取实现和验证上的简洁；  
   - 放弃 extents、B+ 树目录等复杂特性，保留最核心的教育价值。  

2. **一致性保证（思考题 2）**：  
   - 写前日志通过「写日志 → 写头 → 安装事务 → 清空头」确保事务原子性和幂等性；  
   - 崩溃恢复只需要重放日志头中记录的块，确保提交的操作不会丢失、未提交的操作不会半途而废。  

3. **性能优化（思考题 3）**：  
   - 小文件操作主要受限于元数据和日志，优化方向包括批量提交、减少事务次数、目录索引优化等；  
   - 对大文件和顺序 I/O，可以通过增大块、预分配、延迟写回等方式提升吞吐量。  

4. **可扩展性（思考题 4）**：  
   - 当前实现可以通过扩展 `devsw` 或增加新的 inode 类型支持更多设备/特性；  
   - 现代文件系统中的快照、校验、压缩等高级特性可以在此架构基础上继续演进。  

5. **可靠性（思考题 5）**：  
   - 除了在线日志机制，还可以通过离线 fsck 工具做结构性检查与修复；  
   - 通过额外的冗余、校验和（checksum）等手段，可以进一步提高面对硬件故障时的鲁棒性。  

### 改进方向

1. 实现更完整的 `fsck` 工具，自动检查并修复位图与 inode/目录项不一致的问题；  
2. 引入简单的目录索引机制（例如基于哈希的目录），降低大目录下线性查找的开销；  
3. 对日志系统增加性能优化，如批量提交、组提交（group commit）等；  
4. 支持更大的文件系统和更大文件（扩展 `MAXFILE`，引入二级或多级间接块）；  
5. 引入刷盘频率与崩溃模型的可配置项，便于做更系统的性能/可靠性实验。  

---



