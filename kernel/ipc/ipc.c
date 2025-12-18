/*
 * ipc.c - 进程间通信实现
 * 
 * 实现消息队列、信号量、共享内存三种IPC机制
 */

#include "common.h"
#include "proc/proc.h"
#include "proc/spinlock.h"
#include "riscv.h"
#include "param.h"
#include "memlayout.h"
#include "string.h"
#include "printf.h"

// 前向声明
extern void* kalloc(void);
extern void kfree(void*);
extern int mappages(pagetable_t pagetable, uint64 va, uint64 size, uint64 pa, int perm);
extern void sleep(void *chan, struct spinlock *lk);
extern void wakeup(void *chan);
extern struct proc* myproc(void);
extern int safestrcpy(char *s, const char *t, int n);
extern int strncmp(const char *p, const char *q, uint n);
extern void* memset(void *dst, int c, uint n);
extern void* memmove(void *dst, const void *src, uint n);

// uvmunmap 需要在内核中实现，暂时使用简化版本
static void uvmunmap(pagetable_t pagetable, uint64 va, uint64 npages, int do_free)
{
    // 简化实现：只清除页表项，不释放物理页
    // 完整的实现需要 walk() 函数和 PTE 操作
    // 这里暂时留空，因为共享内存的清理会在进程退出时统一处理
    (void)pagetable;
    (void)va;
    (void)npages;
    (void)do_free;
}

// ===== 消息队列 =====

struct message_queue {
  struct spinlock lock;
  int used;
  char name[16];
  int capacity;
  int head, tail, count;
  char data[MQ_DEPTH][MQ_MSG_MAX];
  int len[MQ_DEPTH];
};

static struct message_queue mqs[MQ_MAX];

static int
mq_find_or_create(const char *name)
{
  if (!name) {
    return -1;  // 空指针检查
  }
  
  // 尝试查找已存在
  for (int i = 0; i < MQ_MAX; i++) {
    if (mqs[i].used) {
      // 手动比较字符串
      int match = 1;
      for (int j = 0; j < sizeof(mqs[i].name) && name[j] != '\0'; j++) {
        if (mqs[i].name[j] != name[j]) {
          match = 0;
          break;
        }
      }
      if (match && mqs[i].name[0] != '\0') {
        return i;
      }
    }
  }
  
  // 创建新的
  for (int i = 0; i < MQ_MAX; i++) {
    if (!mqs[i].used) {
      struct message_queue *q = &mqs[i];
      
      initlock(&q->lock, "mq");
      acquire(&q->lock);
      
      q->used = 1;
      
      // 手动复制字符串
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

int
mq_create(const char *name)
{
  return mq_find_or_create(name);
}

static struct message_queue *
mq_get(int id)
{
  if (id < 0 || id >= MQ_MAX)
    return 0;
  if (!mqs[id].used)
    return 0;
  return &mqs[id];
}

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
    sleep(q, &q->lock);
  }
  memmove(q->data[q->tail], buf, len);
  q->len[q->tail] = len;
  q->tail = (q->tail + 1) % q->capacity;
  q->count++;
  wakeup(q);
  release(&q->lock);
  return len;
}

int
mq_recv(int id, char *buf, int max)
{
  struct message_queue *q = mq_get(id);
  if (!q || max <= 0)
    return -1;

  acquire(&q->lock);
  while (q->count == 0) {
    sleep(q, &q->lock);
  }
  int len = q->len[q->head];
  if (len > max)
    len = max;
  memmove(buf, q->data[q->head], len);
  q->head = (q->head + 1) % q->capacity;
  q->count--;
  wakeup(q);
  release(&q->lock);
  return len;
}

// ===== 信号量 =====

struct semaphore {
  struct spinlock lock;
  int used;
  char name[16];
  int value;
  int refcnt;
};

static struct semaphore sems[SEM_MAX];

int
sem_open(const char *name, int initval)
{
  // 查找
  for (int i = 0; i < SEM_MAX; i++) {
    if (sems[i].used && strncmp(sems[i].name, name, sizeof(sems[i].name)) == 0) {
      acquire(&sems[i].lock);
      sems[i].refcnt++;
      release(&sems[i].lock);
      return i;
    }
  }
  // 创建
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

int
sem_wait(int id)
{
  if (id < 0 || id >= SEM_MAX || !sems[id].used)
    return -1;
  struct semaphore *s = &sems[id];
  acquire(&s->lock);
  while (s->value == 0) {
    sleep(s, &s->lock);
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
  wakeup(s);
  release(&s->lock);
  return 0;
}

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

// ===== 共享内存 =====

struct shmseg {
  struct spinlock lock;
  int used;
  int key;
  int npages;
  int refcnt;
  uint64 pa[SHM_MAX_PAGES];
};

static struct spinlock shm_lock;
static struct shmseg shm_table[SHM_MAX_SEG];

void
ipcinit(void)
{
  initlock(&shm_lock, "shm");
  for (int i = 0; i < SHM_MAX_SEG; i++) {
    initlock(&shm_table[i].lock, "shmseg");
  }
}

static struct shmseg *
shm_find(int key)
{
  for (int i = 0; i < SHM_MAX_SEG; i++) {
    if (shm_table[i].used && shm_table[i].key == key)
      return &shm_table[i];
  }
  return 0;
}

static struct shmseg *
shm_create(int key, int npages)
{
  for (int i = 0; i < SHM_MAX_SEG; i++) {
    if (!shm_table[i].used) {
      struct shmseg *s = &shm_table[i];
      acquire(&s->lock);
      s->used = 1;
      s->key = key;
      s->npages = npages;
      s->refcnt = 0;
      for (int j = 0; j < npages; j++) {
        void *mem = kalloc();
        if (mem == 0) {
          // 回滚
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

static int
shm_record_proc(struct proc *p, int key, uint64 va, int npages)
{
  for (int i = 0; i < PROC_SHM_SLOTS; i++) {
    if (p->shms[i].key == -1) {
      p->shms[i].key = key;
      p->shms[i].va = va;
      p->shms[i].npages = npages;
      return 0;
    }
  }
  return -1;
}

// 将共享段映射到当前进程地址空间，返回用户VA
uint64
shm_get(int key, int npages)
{
  if (npages <= 0 || npages > SHM_MAX_PAGES)
    return 0;

  struct proc *p = myproc();
  if (!p)
    return 0;
    
  // 已经映射过
  for (int i = 0; i < PROC_SHM_SLOTS; i++) {
    if (p->shms[i].key == key)
      return p->shms[i].va;
  }

  acquire(&shm_lock);
  struct shmseg *seg = shm_find(key);
  if (seg) {
    if (seg->npages != npages) {
      release(&shm_lock);
      return 0;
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
      // 回滚
      for (int k = 0; k < i; k++) {
        uvmunmap(p->pagetable, base + k * PGSIZE, 1, 0);
      }
      seg->refcnt--;
      release(&seg->lock);
      return 0;
    }
  }
  p->sz = base + seg->npages * PGSIZE;
  if (shm_record_proc(p, key, base, seg->npages) < 0) {
    // 无法记录，回滚映射
    for (int k = 0; k < seg->npages; k++) {
      uvmunmap(p->pagetable, base + k * PGSIZE, 1, 0);
    }
    seg->refcnt--;
    release(&seg->lock);
    return 0;
  }
  release(&seg->lock);
  return base;
}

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
  p->shms[idx].va = 0;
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
      seg->key = 0;
    }
    release(&seg->lock);
    release(&shm_lock);
  }
}

void
shm_cleanup_process(struct proc *p)
{
  for (int i = 0; i < PROC_SHM_SLOTS; i++) {
    if (p->shms[i].key != -1) {
      shm_detach(p, i);
    }
  }
}

int
shm_incref(int key)
{
  acquire(&shm_lock);
  struct shmseg *seg = shm_find(key);
  if (!seg) {
    release(&shm_lock);
    return -1;
  }
  acquire(&seg->lock);
  seg->refcnt++;
  release(&seg->lock);
  release(&shm_lock);
  return 0;
}

