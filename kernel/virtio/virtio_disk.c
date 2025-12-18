/*
 * VirtIO磁盘驱动
 *
 * QEMU virtio磁盘设备的驱动程序。
 * 使用QEMU的mmio接口访问virtio。
 * QEMU提供"传统"virtio接口。
 *
 * qemu ... -drive file=fs.img,if=none,format=raw,id=x0 
 *          -device virtio-blk-device,drive=x0,bus=virtio-mmio-bus.0
 */

#include "types.h"
#include "riscv.h"
#include "defs.h"
#include "param.h"
#include "memlayout.h"
#include "spinlock.h"
#include "sleeplock.h"
#include "../fs/fs.h"
#include "../fs/buf.h"
#include "virtio.h"

// virtio mmio寄存器r的地址
#define R(n, r) ((volatile uint32 *)(VIRTION(n) + (r)))

struct disk {
  // queue 0的virtio描述符等的内存。
  // 这是全局的而不是分配的，因为它必须是多个连续页面，
  // 而kalloc()不支持这个。
  char pages[2*PGSIZE];
  
  struct VRingDesc *desc;
  uint16 *avail;
  struct UsedArea *used;

  // 我们自己的簿记
  char free[NUM];  // 描述符是否空闲？
  uint16 used_idx; // 我们已经查看到used[2..NUM]的这个位置

  // 跟踪正在进行的操作的信息，
  // 用于完成中断到达时使用。
  // 按链的第一个描述符索引进行索引。
  struct {
    struct buf *b;
    char status;
  } info[NUM];

  // 是否已初始化？
  int init;

  struct spinlock vdisk_lock;
} __attribute__ ((aligned (PGSIZE))) disk[NDISK];


void
virtio_disk_init(int n)
{
  uint32 status = 0;

  __sync_synchronize();
  if(disk[n].init)
    return;

  initlock(&disk[n].vdisk_lock, "virtio_disk");

  if(*R(n, VIRTIO_MMIO_MAGIC_VALUE) != 0x74726976 ||
     *R(n, VIRTIO_MMIO_VERSION) != 1 ||
     *R(n, VIRTIO_MMIO_DEVICE_ID) != 2 ||
     *R(n, VIRTIO_MMIO_VENDOR_ID) != 0x554d4551){
    panic("could not find virtio disk");
  }

  status |= VIRTIO_CONFIG_S_ACKNOWLEDGE;
  *R(n, VIRTIO_MMIO_STATUS) = status;

  status |= VIRTIO_CONFIG_S_DRIVER;
  *R(n, VIRTIO_MMIO_STATUS) = status;

  // 协商特性
  uint64 features = *R(n, VIRTIO_MMIO_DEVICE_FEATURES);
  features &= ~(1 << VIRTIO_BLK_F_RO);
  features &= ~(1 << VIRTIO_BLK_F_SCSI);
  features &= ~(1 << VIRTIO_BLK_F_CONFIG_WCE);
  features &= ~(1 << VIRTIO_BLK_F_MQ);
  features &= ~(1 << VIRTIO_F_ANY_LAYOUT);
  features &= ~(1 << VIRTIO_RING_F_EVENT_IDX);
  features &= ~(1 << VIRTIO_RING_F_INDIRECT_DESC);
  *R(n, VIRTIO_MMIO_DRIVER_FEATURES) = features;

  // 告诉设备特性协商完成
  status |= VIRTIO_CONFIG_S_FEATURES_OK;
  *R(n, VIRTIO_MMIO_STATUS) = status;

  // 告诉设备我们完全准备好了
  status |= VIRTIO_CONFIG_S_DRIVER_OK;
  *R(n, VIRTIO_MMIO_STATUS) = status;

  *R(n, VIRTIO_MMIO_GUEST_PAGE_SIZE) = PGSIZE;

  // 初始化queue 0
  *R(n, VIRTIO_MMIO_QUEUE_SEL) = 0;
  uint32 max = *R(n, VIRTIO_MMIO_QUEUE_NUM_MAX);
  if(max == 0)
    panic("virtio disk has no queue 0");
  if(max < NUM)
    panic("virtio disk max queue too short");
  *R(n, VIRTIO_MMIO_QUEUE_NUM) = NUM;
  memset(disk[n].pages, 0, sizeof(disk[n].pages));
  *R(n, VIRTIO_MMIO_QUEUE_PFN) = ((uint64)disk[n].pages) >> PGSHIFT;

  // desc = pages -- num * VRingDesc
  // avail = pages + 0x40 -- 2 * uint16, then num * uint16
  // used = pages + 4096 -- 2 * uint16, then num * vRingUsedElem

  disk[n].desc = (struct VRingDesc *) disk[n].pages;
  disk[n].avail = (uint16*)(((char*)disk[n].desc) + NUM*sizeof(struct VRingDesc));
  disk[n].used = (struct UsedArea *) (disk[n].pages + PGSIZE);

  for(int i = 0; i < NUM; i++)
    disk[n].free[i] = 1;

  disk[n].init = 1;
}

// 查找空闲描述符，标记为非空闲，返回其索引
static int
alloc_desc(int n)
{
  for(int i = 0; i < NUM; i++){
    if(disk[n].free[i]){
      disk[n].free[i] = 0;
      return i;
    }
  }
  return -1;
}

// 将描述符标记为空闲
static void
free_desc(int n, int i)
{
  if(i >= NUM)
    panic("virtio_disk_intr 1");
  if(disk[n].free[i])
    panic("virtio_disk_intr 2");
  disk[n].desc[i].addr = 0;
  disk[n].free[i] = 1;
  wakeup(&disk[n].free[0]);
}

// 释放描述符链
static void
free_chain(int n, int i)
{
  while(1){
    free_desc(n, i);
    if(disk[n].desc[i].flags & VRING_DESC_F_NEXT)
      i = disk[n].desc[i].next;
    else
      break;
  }
}

static int
alloc3_desc(int n, int *idx)
{
  for(int i = 0; i < 3; i++){
    idx[i] = alloc_desc(n);
    if(idx[i] < 0){
      for(int j = 0; j < i; j++)
        free_desc(n, idx[j]);
      return -1;
    }
  }
  return 0;
}

// 执行磁盘读写操作
void
virtio_disk_rw(int n, struct buf *b, int write)
{
  uint64 sector = b->blockno * (BSIZE / 512);

  acquire(&disk[n].vdisk_lock);

  // 规范说传统块操作使用三个描述符：
  // 一个用于type/reserved/sector，一个用于数据，
  // 一个用于1字节状态结果。

  // 分配三个描述符
  int idx[3];
  while(1){
    if(alloc3_desc(n, idx) == 0) {
      break;
    }
    sleep(&disk[n].free[0], &disk[n].vdisk_lock);
  }
  
  // 格式化三个描述符
  // qemu的virtio-blk.c读取它们

  struct virtio_blk_outhdr {
    uint32 type;
    uint32 reserved;
    uint64 sector;
  } buf0;

  if(write)
    buf0.type = VIRTIO_BLK_T_OUT; // 写磁盘
  else
    buf0.type = VIRTIO_BLK_T_IN; // 读磁盘
  buf0.reserved = 0;
  buf0.sector = sector;

  // buf0在内核栈上，不是直接映射的，
  // 因此调用kvmpa()。
  disk[n].desc[idx[0]].addr = (uint64) kvmpa((uint64) &buf0);
  disk[n].desc[idx[0]].len = sizeof(buf0);
  disk[n].desc[idx[0]].flags = VRING_DESC_F_NEXT;
  disk[n].desc[idx[0]].next = idx[1];

  disk[n].desc[idx[1]].addr = (uint64) b->data;
  disk[n].desc[idx[1]].len = BSIZE;
  if(write)
    disk[n].desc[idx[1]].flags = 0; // 设备读b->data
  else
    disk[n].desc[idx[1]].flags = VRING_DESC_F_WRITE; // 设备写b->data
  disk[n].desc[idx[1]].flags |= VRING_DESC_F_NEXT;
  disk[n].desc[idx[1]].next = idx[2];

  disk[n].info[idx[0]].status = 0;
  disk[n].desc[idx[2]].addr = (uint64) &disk[n].info[idx[0]].status;
  disk[n].desc[idx[2]].len = 1;
  disk[n].desc[idx[2]].flags = VRING_DESC_F_WRITE; // 设备写状态
  disk[n].desc[idx[2]].next = 0;

  // 为virtio_disk_intr()记录struct buf
  b->disk = 1;
  disk[n].info[idx[0]].b = b;

  // avail[0]是flags
  // avail[1]告诉设备在avail[2...]中查找多远
  // avail[2...]是设备应处理的desc[]索引
  // 我们只告诉设备我们描述符链中的第一个索引
  disk[n].avail[2 + (disk[n].avail[1] % NUM)] = idx[0];
  __sync_synchronize();
  disk[n].avail[1] = disk[n].avail[1] + 1;

  *R(n, VIRTIO_MMIO_QUEUE_NOTIFY) = 0; // 值是队列号

  // 等待virtio_disk_intr()说请求完成
  while(b->disk == 1) {
    sleep(b, &disk[n].vdisk_lock);
  }

  disk[n].info[idx[0]].b = 0;
  free_chain(n, idx[0]);

  release(&disk[n].vdisk_lock);
}

// 磁盘中断处理
void
virtio_disk_intr(int n)
{
  acquire(&disk[n].vdisk_lock);

  while((disk[n].used_idx % NUM) != (disk[n].used->id % NUM)){
    int id = disk[n].used->elems[disk[n].used_idx].id;

    if(disk[n].info[id].status != 0)
      panic("virtio_disk_intr status");
    
    disk[n].info[id].b->disk = 0;   // 磁盘完成了buf
    wakeup(disk[n].info[id].b);

    disk[n].used_idx = (disk[n].used_idx + 1) % NUM;
  }

  release(&disk[n].vdisk_lock);
}

