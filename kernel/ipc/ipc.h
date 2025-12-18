/*
 * ipc.h - IPC 函数声明
 */

#ifndef _IPC_H_
#define _IPC_H_

// 消息队列
int mq_create(const char *name);
int mq_send(int id, const char *buf, int len);
int mq_recv(int id, char *buf, int max);

// 信号量
int sem_open(const char *name, int initval);
int sem_wait(int id);
int sem_post(int id);
int sem_close(int id);

// 共享内存
void ipcinit(void);
uint64 shm_get(int key, int npages);
void shm_cleanup_process(struct proc *p);
int shm_incref(int key);

#endif /* _IPC_H_ */

