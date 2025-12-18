/*
 * sysipc.c - IPC 系统调用实现
 */

#include "common.h"
#include "proc/proc.h"
#include "syscall/syscall.h"
#include "ipc/ipc.h"
#include "string.h"
#include "param.h"
#include "printf.h"
#include "mm/vm.h"
// pipe.h 放在最后，避免包含 file.h 带来的依赖问题
#include "fs/pipe.h"

extern void argint(int n, int *ip);
extern void argaddr(int n, uint64 *ip);
extern int argstr(int n, char *buf, int max);
extern int fetchaddr(uint64 addr, uint64 *ip);
extern void* kalloc(void);
extern void kfree(void*);

// 管道系统调用
// 注意：完整的 pipe 实现需要文件描述符表支持
// 当前实现为占位符，完整实现需要 proc 结构中有 ofile 字段
uint64
sys_pipe(void)
{
  // TODO: 实现完整的 pipe 系统调用
  // 需要：
  // 1. proc 结构中有 ofile[NOFILE] 字段
  // 2. fdalloc() 函数
  // 3. 文件系统支持
  printf("sys_pipe: not fully implemented yet\n");
  return -1;
}

// 消息队列系统调用
uint64
sys_mq_create(void)
{
  char name[16];
  int ret = argstr(0, name, sizeof(name));
  if(ret < 0)
    return -1;
  return mq_create(name);
}

uint64
sys_mq_send(void)
{
  int id;
  uint64 buf;
  int len;
  
  argint(0, &id);
  argaddr(1, &buf);
  argint(2, &len);
    
  struct proc *p = myproc();
  char *kbuf = (char*)kalloc();
  if(kbuf == 0)
    return -1;
    
  if(copyin(p->pagetable, kbuf, buf, len) < 0) {
    kfree(kbuf);
    return -1;
  }
  
  int ret = mq_send(id, kbuf, len);
  kfree(kbuf);
  return ret;
}

uint64
sys_mq_recv(void)
{
  int id;
  uint64 buf;
  int max;
  
  argint(0, &id);
  argaddr(1, &buf);
  argint(2, &max);
    
  struct proc *p = myproc();
  char *kbuf = (char*)kalloc();
  if(kbuf == 0)
    return -1;
    
  int len = mq_recv(id, kbuf, max);
  if(len < 0) {
    kfree(kbuf);
    return -1;
  }
  
  if(copyout(p->pagetable, buf, kbuf, len) < 0) {
    kfree(kbuf);
    return -1;
  }
  
  kfree(kbuf);
  return len;
}

// 信号量系统调用
uint64
sys_sem_open(void)
{
  char name[16];
  int initval;
  int ret;
  
  ret = argstr(0, name, sizeof(name));
  if(ret < 0)
    return -1;
  argint(1, &initval);
  return sem_open(name, initval);
}

uint64
sys_sem_wait(void)
{
  int id;
  argint(0, &id);
  return sem_wait(id);
}

uint64
sys_sem_post(void)
{
  int id;
  argint(0, &id);
  return sem_post(id);
}

uint64
sys_sem_close(void)
{
  int id;
  argint(0, &id);
  return sem_close(id);
}

// 共享内存系统调用
uint64
sys_shm_get(void)
{
  int key, npages;
  argint(0, &key);
  argint(1, &npages);
  return shm_get(key, npages);
}

