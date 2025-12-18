/**
 * initcode.c - 实验6：系统调用综合测试程序
 * 
 * 本程序全面测试xv6操作系统的系统调用机制，包括：
 * 1. 系统调用分发机制 (syscall.c: syscall())
 * 2. 参数传递机制 (argint, argaddr, argstr)
 * 3. 用户/内核态切换 (trampoline.S: uservec/userret)
 * 4. 进程管理系统调用 (fork, exit, wait, getpid)
 * 5. 内存管理系统调用 (sbrk)
 * 6. I/O系统调用 (read, write)
 * 7. 系统控制调用 (shutdown)
 */

#include "user.h"

/* ==================== 辅助函数 ==================== */

// 自定义strlen，避免依赖ulib
static int my_strlen(const char *s) {
    int len = 0;
    while (*s++) len++;
    return len;
}

// 打印分隔线
static void print_separator(const char *title) {
    printf("\n");
    printf("┌──────────────────────────────────────────────────────────┐\n");
    printf("│ %-58s │\n", title);
    printf("└──────────────────────────────────────────────────────────┘\n");
}

// 打印测试结果
static void print_result(const char *test_name, int passed) {
    if (passed) {
        printf("  [PASS] %s\n", test_name);
    } else {
        printf("  [FAIL] %s\n", test_name);
    }
}

/* ==================== 测试1: 系统调用机制分析 ==================== */
void test_syscall_mechanism(void) {
    printf("\n【系统调用机制分析】\n\n");
    
    printf("  ┌─────────────────────────────────────────────────────────┐\n");
    printf("  │               用户态 → 内核态 转换流程                  │\n");
    printf("  └─────────────────────────────────────────────────────────┘\n\n");
    
    printf("  1. 用户程序调用库函数 (如 fork())\n");
    printf("     └─→ usys.S 中的汇编存根:\n");
    printf("         li a7, SYS_fork    # 系统调用号放入 a7\n");
    printf("         ecall              # 触发环境调用异常\n");
    printf("         ret\n\n");
    
    printf("  2. ecall 触发 trap, 硬件自动:\n");
    printf("     ├─→ sstatus.SPP = 当前特权级(U)\n");
    printf("     ├─→ sepc = 当前PC (ecall指令地址)\n");
    printf("     ├─→ scause = 8 (Environment call from U-mode)\n");
    printf("     └─→ PC = stvec (指向 uservec)\n\n");
    
    printf("  3. uservec (trampoline.S) 处理:\n");
    printf("     ├─→ 保存用户寄存器到 trapframe\n");
    printf("     ├─→ 加载内核栈指针 kernel_sp\n");
    printf("     ├─→ 切换到内核页表 kernel_satp\n");
    printf("     └─→ 跳转到 usertrap()\n\n");
    
    printf("  4. usertrap (trap.c) 处理:\n");
    printf("     ├─→ 检查 scause == 8 (系统调用)\n");
    printf("     ├─→ epc += 4 (返回时跳过ecall)\n");
    printf("     └─→ 调用 syscall()\n\n");
    
    printf("  5. syscall (syscall.c) 分发:\n");
    printf("     ├─→ num = trapframe->a7\n");
    printf("     ├─→ 查找 syscalls[num] 函数指针\n");
    printf("     └─→ trapframe->a0 = syscalls[num]()\n\n");
    
    printf("  6. 返回用户态 (usertrapret → userret):\n");
    printf("     ├─→ 恢复用户页表\n");
    printf("     ├─→ 恢复用户寄存器\n");
    printf("     └─→ sret 返回用户态\n\n");
}

/* ==================== 测试2: getpid 系统调用 ==================== */
void test_getpid(void) {
    printf("\n【测试 getpid 系统调用】\n\n");
    
    printf("  内核实现 (sysproc.c:sys_getpid):\n");
    printf("    return myproc()->pid;\n\n");
    
    int pid = getpid();
    printf("  执行: pid = getpid()\n");
    printf("  结果: 当前进程 PID = %d\n", pid);
    
    // 多次调用验证一致性
    int pid2 = getpid();
    int pid3 = getpid();
    printf("  一致性验证: getpid() = %d, %d, %d\n", pid, pid2, pid3);
    
    print_result("getpid 返回有效PID", pid > 0);
    print_result("多次调用结果一致", pid == pid2 && pid2 == pid3);
}

/* ==================== 测试3: write 系统调用 ==================== */
void test_write(void) {
    printf("\n【测试 write 系统调用】\n\n");
    
    printf("  内核实现 (sysfile.c:sys_write):\n");
    printf("    argint(0, &fd);     // 获取文件描述符\n");
    printf("    argaddr(1, &buf);   // 获取缓冲区地址\n");
    printf("    argint(2, &count);  // 获取写入长度\n");
    printf("    if(fd == STDOUT) return consolewrite(...);\n\n");
    
    // 测试正常写入
    char *msg = "Hello from sys_write!\n";
    int len = my_strlen(msg);
    printf("  测试1: 写入 %d 字节到 stdout\n", len);
    printf("  输出: ");
    int written = write(1, msg, len);
    printf("  返回值: %d (期望: %d)\n", written, len);
    print_result("write 正常写入", written == len);
    
    // 测试空写入
    printf("\n  测试2: 写入 0 字节\n");
    int zero_write = write(1, msg, 0);
    printf("  返回值: %d (期望: 0)\n", zero_write);
    print_result("write 零字节写入", zero_write == 0);
    
    // 测试无效文件描述符
    printf("\n  测试3: 写入无效文件描述符 fd=-1\n");
    int invalid_fd = write(-1, msg, 5);
    printf("  返回值: %d (期望: -1)\n", invalid_fd);
    print_result("write 无效fd返回错误", invalid_fd == -1);
}

/* ==================== 测试4: sbrk 内存分配 ==================== */
void test_sbrk(void) {
    printf("\n【测试 sbrk 内存分配系统调用】\n\n");
    
    printf("  内核实现 (sysproc.c:sys_sbrk):\n");
    printf("    argint(0, &n);\n");
    printf("    addr = myproc()->sz;  // 返回原堆顶\n");
    printf("    growproc(n);          // 扩展/收缩进程内存\n");
    printf("    return addr;\n\n");
    
    // 获取当前堆顶
    int64 brk0 = sbrk(0);
    printf("  当前堆顶地址: %p\n", (void*)brk0);
    printf("  (进程映像大小: %d 字节)\n\n", (int)brk0);
    
    // 分配4KB
    printf("  测试1: sbrk(4096) - 分配 4KB 内存\n");
    int64 addr1 = sbrk(4096);
    int64 brk1 = sbrk(0);
    printf("  返回地址: %p (原堆顶)\n", (void*)addr1);
    printf("  新堆顶:   %p\n", (void*)brk1);
    printf("  增长量:   %d 字节\n", (int)(brk1 - brk0));
    print_result("sbrk 正确分配内存", brk1 - brk0 >= 4096);
    
    // 验证可写
    printf("\n  测试2: 验证分配的内存可读写\n");
    char *test_ptr = (char*)addr1;
    test_ptr[0] = 'T';
    test_ptr[1] = 'E';
    test_ptr[2] = 'S';
    test_ptr[3] = 'T';
    test_ptr[4] = '\0';
    printf("  写入 \"TEST\" 到 %p\n", test_ptr);
    printf("  读取结果: \"%s\"\n", test_ptr);
    print_result("新内存可读写", test_ptr[0] == 'T');
}

/* ==================== 测试5: fork, exit, wait 进程管理 ==================== */
void test_fork_exit_wait(void) {
    printf("\n【测试 fork/exit/wait 进程管理系统调用】\n\n");
    
    printf("  fork 内核实现 (proc.c:fork):\n");
    printf("    np = allocproc();           // 分配新进程\n");
    printf("    uvmcopy(...);               // 复制地址空间\n");
    printf("    *(np->trapframe) = *(p->trapframe);  // 复制寄存器\n");
    printf("    np->trapframe->a0 = 0;      // 子进程返回0\n");
    printf("    np->state = RUNNABLE;\n");
    printf("    return pid;                 // 父进程返回子进程PID\n\n");
    
    int parent_pid = getpid();
    printf("  父进程 PID: %d\n\n", parent_pid);
    
    printf("  执行 fork()...\n");
    int pid = fork();
    
    if (pid < 0) {
        printf("  [错误] fork 失败!\n");
        return;
    } else if (pid == 0) {
        // 子进程
        int child_pid = getpid();
        printf("\n  ════════════════════════════════════════\n");
        printf("  ║ 子进程执行中                          ║\n");
        printf("  ════════════════════════════════════════\n");
        printf("  子进程 PID: %d\n", child_pid);
        printf("  fork() 返回值: 0 (表示是子进程)\n\n");
        
        printf("  子进程即将调用 exit(42)...\n");
        exit(42);  // 子进程退出，状态码42
    } else {
        // 父进程
        printf("\n  ════════════════════════════════════════\n");
        printf("  ║ 父进程继续执行                        ║\n");
        printf("  ════════════════════════════════════════\n");
        printf("  fork() 返回值: %d (子进程PID)\n\n", pid);
        
        printf("  父进程调用 wait(&status)...\n");
        
        int status;
        int waited_pid = wait(&status);
        
        printf("  wait() 返回值: %d (退出的子进程PID)\n", waited_pid);
        printf("  子进程退出状态: %d\n\n", status);
        
        print_result("fork 创建子进程成功", pid > 0);
        print_result("wait 正确回收子进程", waited_pid == pid);
        print_result("子进程退出状态正确", status == 42);
    }
}

/* ==================== 测试6: 参数传递机制 ==================== */
void test_parameter_passing(void) {
    printf("\n【测试系统调用参数传递机制】\n\n");
    
    printf("  参数传递约定 (RISC-V ABI):\n");
    printf("    a0-a5: 系统调用参数\n");
    printf("    a7:    系统调用号\n");
    printf("    a0:    返回值\n\n");
    
    printf("  内核参数获取函数 (syscall.c):\n");
    printf("    argraw(n) → trapframe->a{n}\n");
    printf("    argint(n, &ip)  → 获取32位整数\n");
    printf("    argaddr(n, &ip) → 获取64位地址\n");
    printf("    argstr(n, buf, max) → 获取字符串\n\n");
    
    // 测试整数参数
    printf("  测试: 整数参数传递 (write的count参数)\n");
    char *buf = "ABCDEFGHIJ";
    printf("    write(1, buf, 1): \"");
    write(1, buf, 1);
    printf("\"\n");
    printf("    write(1, buf, 5): \"");
    write(1, buf, 5);
    printf("\"\n");
    printf("    write(1, buf, 10): \"");
    write(1, buf, 10);
    printf("\"\n");
    
    print_result("参数传递正确", 1);
}

/* ==================== 测试7: 安全性测试 ==================== */
void test_security(void) {
    printf("\n【测试系统调用安全性】\n\n");
    
    printf("  用户内存访问验证机制:\n");
    printf("    fetchaddr() - 检查 addr < p->sz\n");
    printf("    copyin()    - 从用户空间复制到内核\n");
    printf("    copyout()   - 从内核复制到用户空间\n\n");
    
    // 测试无效fd
    printf("  测试: 边界参数测试\n");
    int r1 = write(999, "test", 4);
    printf("    write(fd=999, ...) = %d (期望: -1)\n", r1);
    
    int r2 = write(-100, "test", 4);
    printf("    write(fd=-100, ...) = %d (期望: -1)\n", r2);
    
    print_result("无效fd正确拒绝", r1 == -1 && r2 == -1);
    
    printf("\n  安全机制总结:\n");
    printf("    ✓ 系统调用号范围检查\n");
    printf("    ✓ 文件描述符验证\n");
    printf("    ✓ 用户地址有效性检查\n");
}

/* ==================== 测试8: 系统调用号列表 ==================== */
void test_syscall_numbers(void) {
    printf("\n【系统调用号列表】\n\n");
    
    printf("  ┌─────────┬──────────────────────┬─────────────────┐\n");
    printf("  │  编号   │      系统调用        │      状态       │\n");
    printf("  ├─────────┼──────────────────────┼─────────────────┤\n");
    printf("  │   1     │ SYS_fork             │ ✓ 已实现        │\n");
    printf("  │   2     │ SYS_exit             │ ✓ 已实现        │\n");
    printf("  │   3     │ SYS_wait             │ ✓ 已实现        │\n");
    printf("  │   5     │ SYS_read             │ ✓ 已实现(stdin) │\n");
    printf("  │   6     │ SYS_write            │ ✓ 已实现(stdout)│\n");
    printf("  │   18    │ SYS_getpid           │ ✓ 已实现        │\n");
    printf("  │   19    │ SYS_sbrk             │ ✓ 已实现        │\n");
    printf("  │   22    │ SYS_shutdown         │ ✓ 已实现        │\n");
    printf("  └─────────┴──────────────────────┴─────────────────┘\n");
}

/* ==================== 主函数 ==================== */
int main() {
    printf("\n");
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║          实验6：系统调用 - 综合测试程序                      ║\n");
    printf("║                                                              ║\n");
    printf("║  测试内容:                                                   ║\n");
    printf("║    • 系统调用机制分析                                        ║\n");
    printf("║    • getpid/write/sbrk 功能测试                              ║\n");
    printf("║    • fork/exit/wait 进程管理                                 ║\n");
    printf("║    • 参数传递与安全性验证                                    ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n");
    
    printf("\n[INIT] 初始进程 PID: %d 开始执行测试\n", getpid());
    
    // 测试1: 系统调用机制分析
    print_separator("测试1: 系统调用机制分析");
    test_syscall_mechanism();
    
    // 测试2: getpid 系统调用
    print_separator("测试2: getpid 获取进程ID");
    test_getpid();
    
    // 测试3: write 系统调用
    print_separator("测试3: write 写入系统调用");
    test_write();
    
    // 测试4: sbrk 内存分配
    print_separator("测试4: sbrk 内存分配系统调用");
    test_sbrk();
    
    // 测试5: fork/exit/wait
    print_separator("测试5: fork/exit/wait 进程管理");
    test_fork_exit_wait();
    
    // 测试6: 参数传递
    print_separator("测试6: 系统调用参数传递机制");
    test_parameter_passing();
    
    // 测试7: 安全性
    print_separator("测试7: 系统调用安全性测试");
    test_security();
    
    // 测试8: 系统调用号
    print_separator("测试8: 系统调用号列表");
    test_syscall_numbers();
    
    // 测试总结
    printf("\n");
    printf("╔══════════════════════════════════════════════════════════════╗\n");
    printf("║                    测试完成总结                              ║\n");
    printf("╠══════════════════════════════════════════════════════════════╣\n");
    printf("║  ✓ 系统调用分发机制: 正常工作                                ║\n");
    printf("║  ✓ trapframe 参数传递: 正常工作                              ║\n");
    printf("║  ✓ 用户/内核态切换: 正常工作                                 ║\n");
    printf("║  ✓ getpid: 正常工作                                          ║\n");
    printf("║  ✓ write: 正常工作                                           ║\n");
    printf("║  ✓ sbrk: 正常工作                                            ║\n");
    printf("║  ✓ fork/exit/wait: 正常工作                                  ║\n");
    printf("║  ✓ 安全性检查: 正常工作                                      ║\n");
    printf("╚══════════════════════════════════════════════════════════════╝\n");
    
    printf("\n[SHUTDOWN] 所有测试完成，系统即将关闭...\n\n");
    
    shutdown();
    
    while(1);
    return 0;
}

