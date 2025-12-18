/*
 * 日志系统 (Write-Ahead Logging)
 *
 * 支持并发文件系统调用的简单日志实现。
 *
 * 一个日志事务包含多个文件系统调用的更新。日志系统只在没有活跃的
 * 文件系统调用时才提交。因此永远不需要考虑提交是否会将未完成的
 * 系统调用更新写入磁盘。
 *
 * 系统调用应该调用 begin_op()/end_op() 来标记开始和结束。
 * 通常 begin_op() 只是增加正在进行的文件系统调用计数并返回。
 * 但如果它认为日志空间即将用尽，则会休眠等待最后一个
 * outstanding 的 end_op() 提交。
 *
 * 日志是一个物理重做日志，包含磁盘块。
 * 磁盘上的日志格式：
 *   头块，包含块 A、B、C... 的块号
 *   块 A
 *   块 B
 *   块 C
 *   ...
 * 日志追加是同步的。
 */

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "fs.h"
#include "buf.h"

// 日志头的内容，用于磁盘上的头块和在内存中跟踪提交前的日志块号
struct logheader {
  int n;
  int block[LOGSIZE];
};

struct log {
  struct spinlock lock;
  int start;
  int size;
  int outstanding; // 有多少文件系统调用正在执行
  int committing;  // 正在提交中，请等待
  int dev;
  struct logheader lh;
};
struct log log[NDISK];

static void recover_from_log(int);
static void commit(int);

void
initlog(int dev, struct superblock *sb)
{
  if (sizeof(struct logheader) >= BSIZE)
    panic("initlog: too big logheader");

  initlock(&log[dev].lock, "log");
  log[dev].start = sb->logstart;
  log[dev].size = sb->nlog;
  log[dev].dev = dev;

  recover_from_log(dev);
}

// 将已提交的块从日志复制到它们的原始位置
static void
install_trans(int dev)
{
  int tail;

  for (tail = 0; tail < log[dev].lh.n; tail++) {
    struct buf *lbuf = bread(dev, log[dev].start+tail+1); // 读日志块
    struct buf *dbuf = bread(dev, log[dev].lh.block[tail]); // 读目标块
    memmove(dbuf->data, lbuf->data, BSIZE);  // 复制块到目标
    bwrite(dbuf);  // 写目标到磁盘
    bunpin(dbuf);
    brelse(lbuf);
    brelse(dbuf);
  }
}

// 从磁盘读取日志头到内存日志头
static void
read_head(int dev)
{
  struct buf *buf = bread(dev, log[dev].start);
  struct logheader *lh = (struct logheader *) (buf->data);
  int i;
  log[dev].lh.n = lh->n;
  for (i = 0; i < log[dev].lh.n; i++) {
    log[dev].lh.block[i] = lh->block[i];
  }
  brelse(buf);
}

// 将内存日志头写入磁盘。
// 这是当前事务真正提交的时刻。
static void
write_head(int dev)
{
  struct buf *buf = bread(dev, log[dev].start);
  struct logheader *hb = (struct logheader *) (buf->data);
  int i;
  hb->n = log[dev].lh.n;
  for (i = 0; i < log[dev].lh.n; i++) {
    hb->block[i] = log[dev].lh.block[i];
  }
  bwrite(buf);
  brelse(buf);
}

static void
recover_from_log(int dev)
{
  read_head(dev);
  install_trans(dev); // 如果已提交，从日志复制到磁盘
  log[dev].lh.n = 0;
  write_head(dev); // 清除日志
}

// 在每个文件系统调用开始时调用
void
begin_op(int dev)
{
  acquire(&log[dev].lock);
  while(1){
    if(log[dev].committing){
      sleep(&log, &log[dev].lock);
    } else if(log[dev].lh.n + (log[dev].outstanding+1)*MAXOPBLOCKS > LOGSIZE){
      // 此操作可能耗尽日志空间；等待提交
      sleep(&log, &log[dev].lock);
    } else {
      log[dev].outstanding += 1;
      release(&log[dev].lock);
      break;
    }
  }
}

// 在每个文件系统调用结束时调用。
// 如果这是最后一个未完成的操作，则提交。
void
end_op(int dev)
{
  int do_commit = 0;

  acquire(&log[dev].lock);
  log[dev].outstanding -= 1;
  if(log[dev].committing)
    panic("log[dev].committing");
  if(log[dev].outstanding == 0){
    do_commit = 1;
    log[dev].committing = 1;
  } else {
    // begin_op() 可能在等待日志空间，
    // 减少 log[dev].outstanding 已经减少了预留空间。
    wakeup(&log);
  }
  release(&log[dev].lock);

  if(do_commit){
    // 不持有锁调用 commit，因为不允许持锁睡眠。
    commit(dev);
    acquire(&log[dev].lock);
    log[dev].committing = 0;
    wakeup(&log);
    release(&log[dev].lock);
  }
}

// 将修改后的块从缓存复制到日志
static void
write_log(int dev)
{
  int tail;

  for (tail = 0; tail < log[dev].lh.n; tail++) {
    struct buf *to = bread(dev, log[dev].start+tail+1); // 日志块
    struct buf *from = bread(dev, log[dev].lh.block[tail]); // 缓存块
    memmove(to->data, from->data, BSIZE);
    bwrite(to);  // 写日志
    brelse(from);
    brelse(to);
  }
}

static void
commit(int dev)
{
  if (log[dev].lh.n > 0) {
    write_log(dev);     // 将修改块从缓存写入日志
    write_head(dev);    // 写头到磁盘 -- 真正的提交
    install_trans(dev); // 现在将写操作安装到原始位置
    log[dev].lh.n = 0;
    write_head(dev);    // 从日志中擦除事务
  }
}

// 调用者已修改 b->data 并完成了对缓冲区的使用。
// 记录块号并通过增加 refcnt 将其固定在缓存中。
// commit()/write_log() 将执行磁盘写入。
//
// log_write() 替换 bwrite()；典型用法是：
//   bp = bread(...)
//   modify bp->data[]
//   log_write(bp)
//   brelse(bp)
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
  for (i = 0; i < log[dev].lh.n; i++) {
    if (log[dev].lh.block[i] == b->blockno)   // 日志吸收
      break;
  }
  log[dev].lh.block[i] = b->blockno;
  if (i == log[dev].lh.n) {  // 添加新块到日志？
    bpin(b);
    log[dev].lh.n++;
  }
  release(&log[dev].lock);
}

