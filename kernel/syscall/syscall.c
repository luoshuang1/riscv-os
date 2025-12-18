/*
 * syscall.c - 系统调用分发机制
 * 
 * 实验6：系统调用
 * 
 * 功能概述：
 * - syscall(): 系统调用分发函数，从trapframe提取调用号并分发
 * - argint/argaddr/argstr: 参数提取辅助函数
 * - fetchaddr/fetchstr: 从用户空间安全读取数据
 */

#include "common.h"
#include "riscv.h"
#include "proc/proc.h"
#include "syscall/syscall.h"
#include "printf.h"
#include "string.h"

/* ========== 参数提取函数 ========== */

/*
 * fetchaddr - 从用户空间获取一个64位地址
 * 
 * 参数：
 *   addr - 用户空间地址
 *   ip   - 存放结果的指针
 * 
 * 返回：0成功，-1失败
 */
int
fetchaddr(uint64 addr, uint64 *ip)
{
    struct proc *p = myproc();
    
    // 检查地址是否在用户地址空间范围内
    if(addr >= p->sz || addr + sizeof(uint64) > p->sz)
        return -1;
    
    // 简化实现：直接复制（完整版本需要使用copyin）
    *ip = *(uint64*)addr;
    return 0;
}

/*
 * fetchstr - 从用户空间获取以null结尾的字符串
 * 
 * 返回：字符串长度（不含null），-1表示失败
 */
int
fetchstr(uint64 addr, char *buf, int max)
{
    struct proc *p = myproc();
    
    if(addr >= p->sz)
        return -1;
    
    // 简化实现：逐字符复制
    int i;
    for(i = 0; i < max - 1; i++) {
        if(addr + i >= p->sz)
            return -1;
        buf[i] = *(char*)(addr + i);
        if(buf[i] == '\0')
            break;
    }
    buf[i] = '\0';
    
    return i;
}

/*
 * argraw - 获取第n个系统调用参数的原始值
 * 
 * RISC-V调用约定：a0-a5存放参数，a7存放系统调用号
 */
static uint64
argraw(int n)
{
    struct proc *p = myproc();
    
    if(p->trapframe == 0)
        return 0;
    
    switch (n) {
        case 0: return p->trapframe->a0;
        case 1: return p->trapframe->a1;
        case 2: return p->trapframe->a2;
        case 3: return p->trapframe->a3;
        case 4: return p->trapframe->a4;
        case 5: return p->trapframe->a5;
    }
    
    printf("argraw: invalid argument index %d\n", n);
    return (uint64)-1;
}

/*
 * argint - 获取第n个32位整数参数
 */
void
argint(int n, int *ip)
{
    *ip = (int)argraw(n);
}

/*
 * argaddr - 获取第n个地址参数
 */
void
argaddr(int n, uint64 *ip)
{
    *ip = argraw(n);
}

/*
 * argstr - 获取第n个字符串参数
 * 
 * 返回：字符串长度，-1表示失败
 */
int
argstr(int n, char *buf, int max)
{
    uint64 addr;
    argaddr(n, &addr);
    return fetchstr(addr, buf, max);
}

/* ========== 系统调用处理函数声明 ========== */

extern uint64 sys_fork(void);
extern uint64 sys_exit(void);
extern uint64 sys_wait(void);
extern uint64 sys_kill(void);
extern uint64 sys_getpid(void);
extern uint64 sys_sbrk(void);
extern uint64 sys_sleep(void);
extern uint64 sys_uptime(void);
extern uint64 sys_shutdown(void);
extern uint64 sys_gettimeofday(void);
// IPC 系统调用
extern uint64 sys_pipe(void);
extern uint64 sys_mq_create(void);
extern uint64 sys_mq_send(void);
extern uint64 sys_mq_recv(void);
extern uint64 sys_sem_open(void);
extern uint64 sys_sem_wait(void);
extern uint64 sys_sem_post(void);
extern uint64 sys_sem_close(void);
extern uint64 sys_shm_get(void);
// 占位符函数，用于未实现的系统调用
static uint64 sys_not_implemented(void) {
    printf("syscall: not implemented\n");
    return (uint64)-1;
}

// 文件系统相关系统调用暂时使用占位符
// extern uint64 sys_read(void);
// extern uint64 sys_write(void);

/* ========== 系统调用分发表 ========== */

// 数组元素个数宏
#define NELEM(x) (sizeof(x)/sizeof((x)[0]))

// 系统调用处理函数指针数组
static uint64 (*syscalls[])(void) = {
    [SYS_fork]          sys_fork,
    [SYS_exit]          sys_exit,
    [SYS_wait]          sys_wait,
    [SYS_read]          sys_not_implemented,   // 需要文件系统支持
    [SYS_write]         sys_not_implemented,   // 需要文件系统支持
    [SYS_kill]          sys_kill,
    [SYS_getpid]        sys_getpid,
    [SYS_sbrk]          sys_sbrk,
    [SYS_sleep]         sys_sleep,
    [SYS_uptime]        sys_uptime,
    [SYS_shutdown]      sys_shutdown,
    [SYS_gettimeofday]  sys_gettimeofday,
    [SYS_pipe]          sys_pipe,
    [SYS_mq_create]     sys_mq_create,
    [SYS_mq_send]       sys_mq_send,
    [SYS_mq_recv]       sys_mq_recv,
    [SYS_sem_open]      sys_sem_open,
    [SYS_sem_wait]      sys_sem_wait,
    [SYS_sem_post]      sys_sem_post,
    [SYS_sem_close]     sys_sem_close,
    [SYS_shm_get]       sys_shm_get,
};

// 系统调用名称（用于调试）
static const char *syscall_names[] = {
    [SYS_fork]          "fork",
    [SYS_exit]          "exit",
    [SYS_wait]          "wait",
    [SYS_read]          "read",
    [SYS_write]         "write",
    [SYS_kill]          "kill",
    [SYS_getpid]        "getpid",
    [SYS_sbrk]          "sbrk",
    [SYS_sleep]         "sleep",
    [SYS_uptime]        "uptime",
    [SYS_shutdown]      "shutdown",
    [SYS_gettimeofday]  "gettimeofday",
    [SYS_pipe]          "pipe",
    [SYS_mq_create]     "mq_create",
    [SYS_mq_send]       "mq_send",
    [SYS_mq_recv]       "mq_recv",
    [SYS_sem_open]      "sem_open",
    [SYS_sem_wait]      "sem_wait",
    [SYS_sem_post]      "sem_post",
    [SYS_sem_close]     "sem_close",
    [SYS_shm_get]       "shm_get",
};

/* ========== 系统调用分发函数 ========== */

/*
 * syscall - 系统调用分发主函数
 * 
 * 功能：
 * 1. 从trapframe的a7获取系统调用号
 * 2. 查找对应的处理函数
 * 3. 调用处理函数并将返回值存入a0
 * 
 * 调用者：usertrap()
 */
void
syscall(void)
{
    int num;
    struct proc *p = myproc();
    
    if(p == 0 || p->trapframe == 0) {
        printf("syscall: no process or trapframe\n");
        return;
    }
    
    // 从trapframe的a7获取系统调用号
    num = p->trapframe->a7;
    
    // 验证系统调用号并分发
    if(num > 0 && num < NELEM(syscalls) && syscalls[num]) {
        // 调用对应的处理函数，返回值存入a0
        p->trapframe->a0 = syscalls[num]();
    } else {
        printf("%d %s: unknown syscall %d\n",
               p->pid, p->name, num);
        p->trapframe->a0 = (uint64)-1;
    }
}

