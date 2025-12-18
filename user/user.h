/*
 * user.h - 用户空间头文件
 * 
 * 实验6：系统调用
 * 
 * 定义用户程序可用的系统调用接口和库函数
 */

#ifndef _USER_H_
#define _USER_H_

// 基本类型定义
typedef unsigned int   uint;
typedef unsigned short ushort;
typedef unsigned char  uchar;
typedef unsigned long  uint64;
typedef long           int64;
typedef unsigned int   uint32;
typedef int            int32;

// 系统调用接口
int fork(void);
int exit(int) __attribute__((noreturn));
int wait(int*);
int pipe(int*);
int write(int, const void*, int);
int read(int, void*, int);
int close(int);
int kill(int);
int exec(const char*, char**);
int open(const char*, int);
int mknod(const char*, short, short);
int unlink(const char*);
int link(const char*, const char*);
int mkdir(const char*);
int chdir(const char*);
int dup(int);
int getpid(void);
int64 sbrk(int);
int sleep(int);
int uptime(void);
int shutdown(void);

// 用户库函数
char* strcpy(char*, const char*);
void *memmove(void*, const void*, int);
char* strchr(const char*, char c);
int strcmp(const char*, const char*);
void fprintf(int, const char*, ...);
void printf(const char*, ...);
char* gets(char*, int max);
uint strlen(const char*);
void* memset(void*, int, uint);
void* malloc(uint);
void free(void*);
int atoi(const char*);
int memcmp(const void *, const void *, uint);
void *memcpy(void *, const void *, uint);

#endif /* _USER_H_ */

