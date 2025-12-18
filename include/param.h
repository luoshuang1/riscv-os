/*
 * param.h - 系统参数定义
 * 
 * 定义系统级常量，包括进程数、文件描述符数、IPC相关参数等
 */

#ifndef _PARAM_H_
#define _PARAM_H_

#define NPROC        64      // 最大进程数
#define NCPU         8       // 最大CPU数
#define NOFILE       16      // 每个进程最大打开文件数
#define NFILE        100     // 系统最大打开文件数
#define NINODE       50      // 最大inode数
#define NDEV         10      // 最大设备数
#define ROOTDEV      1       // 根文件系统设备号
#define MAXARG       32      // 最大exec参数数

// IPC 相关参数
#define PIPESIZE     512     // 管道缓冲区大小
#define MQ_MAX       16      // 最大消息队列数
#define MQ_DEPTH     32      // 消息队列深度
#define MQ_MSG_MAX   256     // 单条消息最大长度
#define SEM_MAX      32      // 最大信号量数
#define SHM_MAX_SEG  32      // 最大共享内存段数
#define SHM_MAX_PAGES 8      // 每个共享内存段最大页数
#define PROC_SHM_SLOTS 4     // 每个进程最大共享内存段数

#endif /* _PARAM_H_ */

