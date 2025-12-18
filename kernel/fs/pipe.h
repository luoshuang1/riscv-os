/*
 * pipe.h - 管道函数声明
 */

#ifndef _PIPE_H_
#define _PIPE_H_

// 前向声明，避免包含 file.h 带来的依赖问题
struct file;
struct pipe;

int pipealloc(struct file **f0, struct file **f1);
void pipeclose(struct pipe *pi, int writable);
int pipewrite(struct pipe *pi, uint64 addr, int n);
int piperead(struct pipe *pi, uint64 addr, int n);

#endif /* _PIPE_H_ */

