/*
 * 文件系统实现。五层架构：
 *   + Blocks: 原始磁盘块的分配器。
 *   + Log: 多步更新的崩溃恢复。
 *   + Files: inode分配器、读写、元数据。
 *   + Directories: 特殊内容的inode（其他inode的列表！）
 *   + Names: 方便命名的路径，如 /usr/rtm/xv6/fs.c
 *
 * 本文件包含低级文件系统操作例程。
 * 更高级的系统调用实现在 sysfile.c 中。
 */

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "stat.h"
#include "spinlock.h"
#include "proc.h"
#include "sleeplock.h"
#include "fs.h"
#include "buf.h"
#include "file.h"

#define min(a, b) ((a) < (b) ? (a) : (b))
static void itrunc(struct inode*);

// 每个磁盘设备应该有一个超级块，但我们只运行一个设备
struct superblock sb; 

// 读取超级块
static void
readsb(int dev, struct superblock *sb)
{
  struct buf *bp;

  bp = bread(dev, 1);
  memmove(sb, bp->data, sizeof(*sb));
  brelse(bp);
}

// 初始化文件系统
void
fsinit(int dev) {
  readsb(dev, &sb);
  if(sb.magic != FSMAGIC)
    panic("invalid file system");
  initlog(dev, &sb);
}

// 将一个块清零
static void
bzero(int dev, int bno)
{
  struct buf *bp;

  bp = bread(dev, bno);
  memset(bp->data, 0, BSIZE);
  log_write(bp);
  brelse(bp);
}

// 分配一个清零的磁盘块
static uint
balloc(uint dev)
{
  int b, bi, m;
  struct buf *bp;

  bp = 0;
  for(b = 0; b < sb.size; b += BPB){
    bp = bread(dev, BBLOCK(b, sb));
    for(bi = 0; bi < BPB && b + bi < sb.size; bi++){
      m = 1 << (bi % 8);
      if((bp->data[bi/8] & m) == 0){  // 块是否空闲？
        bp->data[bi/8] |= m;  // 标记块为已使用
        log_write(bp);
        brelse(bp);
        bzero(dev, b + bi);
        return b + bi;
      }
    }
    brelse(bp);
  }
  panic("balloc: out of blocks");
}

// 释放一个磁盘块
static void
bfree(int dev, uint b)
{
  struct buf *bp;
  int bi, m;

  bp = bread(dev, BBLOCK(b, sb));
  bi = b % BPB;
  m = 1 << (bi % 8);
  if((bp->data[bi/8] & m) == 0)
    panic("freeing free block");
  bp->data[bi/8] &= ~m;
  log_write(bp);
  brelse(bp);
}

/*
 * Inodes
 *
 * inode描述一个未命名的文件。
 * 磁盘inode结构保存元数据：文件类型、大小、链接数，
 * 以及保存文件内容的块列表。
 *
 * inode在磁盘上按顺序排列，位于 sb.startinode。
 * 每个inode都有一个编号，表示它在磁盘上的位置。
 *
 * 内核在内存中保持一个使用中inode的缓存，
 * 为多个进程同步访问inode提供同步点。
 * 缓存的inode包括不存储在磁盘上的簿记信息：ip->ref和ip->valid。
 *
 * inode及其内存表示在被文件系统其余代码使用前
 * 需要经历一系列状态。
 *
 * * 分配：如果inode的类型（磁盘上）非零则已分配。
 *   ialloc()分配，iput()在引用和链接计数都为零时释放。
 *
 * * 缓存中的引用：如果ip->ref为零则inode缓存条目空闲。
 *   否则ip->ref跟踪指向该条目的内存指针数量
 *   （打开的文件和当前目录）。iget()查找或创建缓存条目
 *   并增加其ref；iput()减少ref。
 *
 * * 有效：只有当ip->valid为1时，inode缓存条目中的信息
 *   （类型、大小等）才是正确的。ilock()从磁盘读取inode
 *   并设置ip->valid，而iput()在ip->ref降为零时清除ip->valid。
 *
 * * 锁定：文件系统代码只有在先锁定inode后
 *   才能检查和修改inode及其内容中的信息。
 *
 * 因此典型的序列是：
 *   ip = iget(dev, inum)
 *   ilock(ip)
 *   ... 检查和修改 ip->xxx ...
 *   iunlock(ip)
 *   iput(ip)
 *
 * ilock()与iget()分离，以便系统调用可以获取inode的长期引用
 * （如打开的文件）并只在短时间内锁定它（如在read()中）。
 * 这种分离还有助于避免路径名查找期间的死锁和竞争。
 * iget()增加ip->ref以便inode保持缓存且指向它的指针保持有效。
 *
 * 许多内部文件系统函数期望调用者已锁定相关的inode；
 * 这让调用者可以创建多步原子操作。
 *
 * icache.lock自旋锁保护icache条目的分配。
 * 由于ip->ref指示条目是否空闲，
 * ip->dev和ip->inum指示条目持有哪个inode，
 * 使用这些字段时必须持有icache.lock。
 *
 * ip->lock睡眠锁保护ip->中除ref、dev和inum以外的所有字段。
 * 要读取或写入该inode的ip->valid、ip->size、ip->type等，
 * 必须持有ip->lock。
 */

struct {
  struct spinlock lock;
  struct inode inode[NINODE];
} icache;

void
iinit()
{
  int i = 0;
  
  initlock(&icache.lock, "icache");
  for(i = 0; i < NINODE; i++) {
    initsleeplock(&icache.inode[i].lock, "inode");
  }
}

static struct inode* iget(uint dev, uint inum);

// 在设备dev上分配一个inode。
// 通过给它类型type来标记为已分配。
// 返回一个未锁定但已分配和引用的inode。
struct inode*
ialloc(uint dev, short type)
{
  int inum;
  struct buf *bp;
  struct dinode *dip;

  for(inum = 1; inum < sb.ninodes; inum++){
    bp = bread(dev, IBLOCK(inum, sb));
    dip = (struct dinode*)bp->data + inum%IPB;
    if(dip->type == 0){  // 空闲inode
      memset(dip, 0, sizeof(*dip));
      dip->type = type;
      log_write(bp);   // 在磁盘上标记为已分配
      brelse(bp);
      return iget(dev, inum);
    }
    brelse(bp);
  }
  panic("ialloc: no inodes");
}

// 将修改后的内存inode复制到磁盘。
// 必须在每次修改ip->xxx字段后调用，
// 因为inode缓存是写穿的。
// 调用者必须持有ip->lock。
void
iupdate(struct inode *ip)
{
  struct buf *bp;
  struct dinode *dip;

  bp = bread(ip->dev, IBLOCK(ip->inum, sb));
  dip = (struct dinode*)bp->data + ip->inum%IPB;
  dip->type = ip->type;
  dip->major = ip->major;
  dip->minor = ip->minor;
  dip->nlink = ip->nlink;
  dip->size = ip->size;
  memmove(dip->addrs, ip->addrs, sizeof(ip->addrs));
  log_write(bp);
  brelse(bp);
}

// 在设备dev上查找编号为inum的inode
// 并返回内存副本。不锁定inode也不从磁盘读取。
static struct inode*
iget(uint dev, uint inum)
{
  struct inode *ip, *empty;

  acquire(&icache.lock);

  // inode是否已缓存？
  empty = 0;
  for(ip = &icache.inode[0]; ip < &icache.inode[NINODE]; ip++){
    if(ip->ref > 0 && ip->dev == dev && ip->inum == inum){
      ip->ref++;
      release(&icache.lock);
      return ip;
    }
    if(empty == 0 && ip->ref == 0)    // 记住空槽
      empty = ip;
  }

  // 回收一个inode缓存条目
  if(empty == 0)
    panic("iget: no inodes");

  ip = empty;
  ip->dev = dev;
  ip->inum = inum;
  ip->ref = 1;
  ip->valid = 0;
  release(&icache.lock);
  
  return ip;
}

// 增加ip的引用计数。
// 返回ip以启用 ip = idup(ip1) 惯用法。
struct inode*
idup(struct inode *ip)
{
  acquire(&icache.lock);
  ip->ref++;
  release(&icache.lock);
  return ip;
}

// 锁定给定的inode。
// 如果需要，从磁盘读取inode。
void
ilock(struct inode *ip)
{
  struct buf *bp;
  struct dinode *dip;

  if(ip == 0 || ip->ref < 1)
    panic("ilock");

  acquiresleep(&ip->lock);

  if(ip->valid == 0){
    bp = bread(ip->dev, IBLOCK(ip->inum, sb));
    dip = (struct dinode*)bp->data + ip->inum%IPB;
    ip->type = dip->type;
    ip->major = dip->major;
    ip->minor = dip->minor;
    ip->nlink = dip->nlink;
    ip->size = dip->size;
    memmove(ip->addrs, dip->addrs, sizeof(ip->addrs));
    brelse(bp);
    ip->valid = 1;
    if(ip->type == 0)
        panic("ilock: no type");
  }
}

// 解锁给定的inode
void
iunlock(struct inode *ip)
{
  if(ip == 0 || !holdingsleep(&ip->lock) || ip->ref < 1)
    panic("iunlock");

  releasesleep(&ip->lock);
}

// 减少内存inode的引用。
// 如果那是最后一个引用，inode缓存条目可以被回收。
// 如果那是最后一个引用且inode没有链接，
// 则释放磁盘上的inode（及其内容）。
// 所有iput()调用必须在事务内，
// 以防需要释放inode。
void
iput(struct inode *ip)
{
  acquire(&icache.lock);

  if(ip->ref == 1 && ip->valid && ip->nlink == 0){
    // inode没有链接且没有其他引用：截断并释放。

    // ip->ref == 1 意味着没有其他进程可以锁定ip，
    // 所以这个acquiresleep()不会阻塞（或死锁）。
    acquiresleep(&ip->lock);

    release(&icache.lock);

    itrunc(ip);
    ip->type = 0;
    iupdate(ip);
    ip->valid = 0;

    releasesleep(&ip->lock);

    acquire(&icache.lock);
  }

  ip->ref--;
  release(&icache.lock);
}

// 常见惯用法：解锁然后释放
void
iunlockput(struct inode *ip)
{
  iunlock(ip);
  iput(ip);
}

/*
 * Inode内容
 *
 * 与每个inode关联的内容（数据）存储在磁盘块中。
 * 前NDIRECT个块号列在ip->addrs[]中。
 * 接下来的NINDIRECT个块列在块ip->addrs[NDIRECT]中。
 */

// 返回inode ip中第n个块的磁盘块地址。
// 如果没有这样的块，bmap分配一个。
static uint
bmap(struct inode *ip, uint bn)
{
  uint addr, *a;
  struct buf *bp;

  if(bn < NDIRECT){
    if((addr = ip->addrs[bn]) == 0)
      ip->addrs[bn] = addr = balloc(ip->dev);
    return addr;
  }
  bn -= NDIRECT;

  if(bn < NINDIRECT){
    // 加载间接块，必要时分配
    if((addr = ip->addrs[NDIRECT]) == 0)
      ip->addrs[NDIRECT] = addr = balloc(ip->dev);
    bp = bread(ip->dev, addr);
    a = (uint*)bp->data;
    if((addr = a[bn]) == 0){
      a[bn] = addr = balloc(ip->dev);
      log_write(bp);
    }
    brelse(bp);
    return addr;
  }

  panic("bmap: out of range");
}

// 截断inode（丢弃内容）。
// 仅当inode没有链接（没有目录项引用它）
// 且没有内存引用（不是打开的文件或当前目录）时调用。
static void
itrunc(struct inode *ip)
{
  int i, j;
  struct buf *bp;
  uint *a;

  for(i = 0; i < NDIRECT; i++){
    if(ip->addrs[i]){
      bfree(ip->dev, ip->addrs[i]);
      ip->addrs[i] = 0;
    }
  }

  if(ip->addrs[NDIRECT]){
    bp = bread(ip->dev, ip->addrs[NDIRECT]);
    a = (uint*)bp->data;
    for(j = 0; j < NINDIRECT; j++){
      if(a[j])
        bfree(ip->dev, a[j]);
    }
    brelse(bp);
    bfree(ip->dev, ip->addrs[NDIRECT]);
    ip->addrs[NDIRECT] = 0;
  }

  ip->size = 0;
  iupdate(ip);
}

// 从inode复制stat信息。
// 调用者必须持有ip->lock。
void
stati(struct inode *ip, struct stat *st)
{
  st->dev = ip->dev;
  st->ino = ip->inum;
  st->type = ip->type;
  st->nlink = ip->nlink;
  st->size = ip->size;
}

// 从inode读取数据。
// 调用者必须持有ip->lock。
// 如果user_dst==1，则dst是用户虚拟地址；
// 否则dst是内核地址。
int
readi(struct inode *ip, int user_dst, uint64 dst, uint off, uint n)
{
  uint tot, m;
  struct buf *bp;

  if(off > ip->size || off + n < off)
    return -1;
  if(off + n > ip->size)
    n = ip->size - off;

  for(tot=0; tot<n; tot+=m, off+=m, dst+=m){
    bp = bread(ip->dev, bmap(ip, off/BSIZE));
    m = min(n - tot, BSIZE - off%BSIZE);
    if(either_copyout(user_dst, dst, bp->data + (off % BSIZE), m) == -1) {
      brelse(bp);
      break;
    }
    brelse(bp);
  }
  return n;
}

// 向inode写入数据。
// 调用者必须持有ip->lock。
// 如果user_src==1，则src是用户虚拟地址；
// 否则src是内核地址。
int
writei(struct inode *ip, int user_src, uint64 src, uint off, uint n)
{
  uint tot, m;
  struct buf *bp;

  if(off > ip->size || off + n < off)
    return -1;
  if(off + n > MAXFILE*BSIZE)
    return -1;

  for(tot=0; tot<n; tot+=m, off+=m, src+=m){
    bp = bread(ip->dev, bmap(ip, off/BSIZE));
    m = min(n - tot, BSIZE - off%BSIZE);
    if(either_copyin(bp->data + (off % BSIZE), user_src, src, m) == -1) {
      brelse(bp);
      break;
    }
    log_write(bp);
    brelse(bp);
  }

  if(n > 0){
    if(off > ip->size)
      ip->size = off;
    // 即使大小没有改变也要将inode写回磁盘，
    // 因为上面的循环可能调用了bmap()并向ip->addrs[]添加了新块。
    iupdate(ip);
  }

  return n;
}

// 目录操作

int
namecmp(const char *s, const char *t)
{
  return strncmp(s, t, DIRSIZ);
}

// 在目录中查找目录项。
// 如果找到，设置*poff为条目的字节偏移。
struct inode*
dirlookup(struct inode *dp, char *name, uint *poff)
{
  uint off, inum;
  struct dirent de;

  if(dp->type != T_DIR)
    panic("dirlookup not DIR");

  for(off = 0; off < dp->size; off += sizeof(de)){
    if(readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      panic("dirlookup read");
    if(de.inum == 0)
      continue;
    if(namecmp(name, de.name) == 0){
      // 条目匹配路径元素
      if(poff)
        *poff = off;
      inum = de.inum;
      return iget(dp->dev, inum);
    }
  }

  return 0;
}

// 将新目录项(name, inum)写入目录dp。
int
dirlink(struct inode *dp, char *name, uint inum)
{
  int off;
  struct dirent de;
  struct inode *ip;

  // 检查name是否不存在
  if((ip = dirlookup(dp, name, 0)) != 0){
    iput(ip);
    return -1;
  }

  // 查找空的dirent
  for(off = 0; off < dp->size; off += sizeof(de)){
    if(readi(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
      panic("dirlink read");
    if(de.inum == 0)
      break;
  }

  strncpy(de.name, name, DIRSIZ);
  de.inum = inum;
  if(writei(dp, 0, (uint64)&de, off, sizeof(de)) != sizeof(de))
    panic("dirlink");

  return 0;
}

// 路径名操作

// 从path复制下一个路径元素到name。
// 返回指向复制的元素之后的元素的指针。
// 返回的路径没有前导斜杠，
// 所以调用者可以检查*path=='\0'来查看name是否是最后一个。
// 如果没有要删除的名字，返回0。
//
// 例子：
//   skipelem("a/bb/c", name) = "bb/c", 设置 name = "a"
//   skipelem("///a//bb", name) = "bb", 设置 name = "a"
//   skipelem("a", name) = "", 设置 name = "a"
//   skipelem("", name) = skipelem("////", name) = 0
//
static char*
skipelem(char *path, char *name)
{
  char *s;
  int len;

  while(*path == '/')
    path++;
  if(*path == 0)
    return 0;
  s = path;
  while(*path != '/' && *path != 0)
    path++;
  len = path - s;
  if(len >= DIRSIZ)
    memmove(name, s, DIRSIZ);
  else {
    memmove(name, s, len);
    name[len] = 0;
  }
  while(*path == '/')
    path++;
  return path;
}

// 查找并返回路径名的inode。
// 如果parent != 0，返回父目录的inode并将最终路径元素复制到name，
// name必须有DIRSIZ字节的空间。
// 必须在事务内调用，因为它调用iput()。
static struct inode*
namex(char *path, int nameiparent, char *name)
{
  struct inode *ip, *next;

  if(*path == '/'){
    ip = iget(ROOTDEV, ROOTINO);
  }
  else
    ip = idup(myproc()->cwd);
  if(ip == 0){
    return 0;
  }
  while((path = skipelem(path, name)) != 0){
    ilock(ip);
    if(ip->type != T_DIR){
      iunlockput(ip);
      return 0;
    }
    if(nameiparent && *path == '\0'){
      // 提前一级停止
      iunlock(ip);
      return ip;
    }
    if((next = dirlookup(ip, name, 0)) == 0){
      iunlockput(ip);
      return 0;
    }
    iunlockput(ip);
    ip = next;
  }
  if(nameiparent){
    iput(ip);
    return 0;
  }

  return ip;
}

struct inode*
namei(char *path)
{
  char name[DIRSIZ];
  return namex(path, 0, name);
}

struct inode*
nameiparent(char *path, char *name)
{
  return namex(path, 1, name);
}

