/*
 * sysproc.c - 进程相关系统调用实现
 * 
 * 实验6：系统调用
 * 
 * 系统调用实现列表：
 * - sys_exit: 终止进程
 * - sys_getpid: 获取进程ID
 * - sys_fork: 创建子进程
 * - sys_wait: 等待子进程
 * - sys_sbrk: 调整堆大小
 * - sys_sleep: 睡眠指定时间
 * - sys_kill: 杀死进程
 * - sys_uptime: 获取系统运行时间
 * - sys_shutdown: 关闭系统
 * - sys_gettimeofday: 获取当前时间
 */

#include "common.h"
#include "riscv.h"
#include "proc/proc.h"
#include "memlayout.h"
#include "printf.h"

/* 外部函数声明 */
extern void argint(int n, int *ip);
extern void argaddr(int n, uint64 *ip);

/*
 * sys_exit - 终止当前进程
 * 
 * 参数：status - 退出状态码（通过a0传递）
 * 返回：不返回
 */
uint64
sys_exit(void)
{
    int n;
    argint(0, &n);
    exit(n);
    return 0;  // not reached
}

/*
 * sys_getpid - 获取当前进程ID
 * 
 * 返回：当前进程的PID
 */
uint64
sys_getpid(void)
{
    return myproc()->pid;
}

/*
 * sys_fork - 创建子进程
 * 
 * 返回：父进程返回子进程PID，子进程返回0，失败返回-1
 */
uint64
sys_fork(void)
{
    return fork();
}

/*
 * sys_wait - 等待子进程退出
 * 
 * 参数：status - 用户空间地址，存储子进程退出状态
 * 返回：子进程PID，无子进程返回-1
 */
uint64
sys_wait(void)
{
    uint64 p;
    argaddr(0, &p);
    return wait(p);
}

/*
 * sys_sbrk - 调整进程堆大小
 * 
 * 参数：n - 增加/减少的字节数（正数增加，负数减少）
 * 返回：原来的堆顶地址，失败返回-1
 */
uint64
sys_sbrk(void)
{
    uint64 addr;
    int n;
    
    argint(0, &n);
    addr = myproc()->sz;  // 保存原来的堆顶地址
    
    if(growproc(n) < 0)
        return (uint64)-1;
    
    return addr;
}

/*
 * sys_sleep - 睡眠指定时间
 * 
 * 参数：n - 睡眠的tick数
 * 返回：0成功，-1失败
 * 
 * 当前实现：占位符，直接返回0
 */
uint64
sys_sleep(void)
{
    // 简化实现：不实际睡眠
    return 0;
}

/*
 * sys_kill - 杀死指定进程
 * 
 * 参数：pid - 要杀死的进程ID
 * 返回：0成功，-1失败
 * 
 * 当前实现：占位符
 */
uint64
sys_kill(void)
{
    // 占位符实现
    return (uint64)-1;
}

/*
 * sys_uptime - 获取系统运行时间
 * 
 * 返回：自系统启动以来的tick数
 * 
 * 当前实现：占位符
 */
uint64
sys_uptime(void)
{
    // 占位符实现
    return (uint64)-1;
}

/*
 * sys_shutdown - 关闭系统
 * 
 * 使用QEMU的特殊关机地址
 */
uint64
sys_shutdown(void)
{
    #define TEST_FINISHER_PASS 0x5555
    #define TEST_DEVICE 0x100000  // QEMU virt 平台测试设备地址
    
    printf("[SHUTDOWN] System shutting down...\n");
    
    // QEMU virt平台的关机方式
    volatile uint32 *test_dev = (volatile uint32 *)TEST_DEVICE;
    *test_dev = TEST_FINISHER_PASS;
    
    // 如果上面的方法失败，执行无限循环
    while(1) {
        asm volatile("wfi");
    }
    
    return 0;  // not reached
}

/*
 * sys_gettimeofday - 获取当前时间
 * 
 * 参数：tv_addr - 用户空间的timeval结构体地址
 * 返回：0成功，-1失败
 * 
 * 当前实现：占位符
 */
uint64
sys_gettimeofday(void)
{
    // 占位符实现
    return 0;
}

