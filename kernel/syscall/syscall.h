/*
 * syscall.h - 系统调用号定义
 * 
 * 实验6：系统调用
 * 
 * 系统调用号是用户程序与内核之间的"语言"
 * 每个系统调用都有一个唯一的整数标识符
 */

#ifndef _SYSCALL_H_
#define _SYSCALL_H_

// System call numbers
#define SYS_fork          1
#define SYS_exit          2
#define SYS_wait          3
#define SYS_pipe          4
#define SYS_read          5
#define SYS_write         6
#define SYS_close         7
#define SYS_kill          8
#define SYS_exec          9
#define SYS_open          10
#define SYS_mknod         11
#define SYS_unlink        12
#define SYS_fstat         13
#define SYS_link          14
#define SYS_mkdir         15
#define SYS_chdir         16
#define SYS_dup           17
#define SYS_getpid        18
#define SYS_sbrk          19
#define SYS_sleep         20
#define SYS_uptime        21
#define SYS_shutdown      22
#define SYS_gettimeofday  23

// IPC 系统调用
#define SYS_mq_create     24
#define SYS_mq_send       25
#define SYS_mq_recv      26
#define SYS_sem_open     27
#define SYS_sem_wait     28
#define SYS_sem_post     29
#define SYS_sem_close    30
#define SYS_shm_get      31

// 系统调用总数
#define NSYSCALL          32

#endif /* _SYSCALL_H_ */

