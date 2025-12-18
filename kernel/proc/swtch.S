/*
 * swtch.S - 上下文切换汇编实现
 * 
 * 实验5：进程管理与调度
 * 
 * void swtch(struct context *old, struct context *new);
 * 
 * 功能：
 * - 将当前寄存器保存到old结构体
 * - 从new结构体恢复寄存器
 * - 返回到new上下文的ra地址
 * 
 * 只保存被调用者保存寄存器（callee-saved）：
 * - ra (返回地址)
 * - sp (栈指针)
 * - s0-s11 (保存寄存器)
 * 
 * 调用者保存寄存器由C调用约定保证已在栈上保存
 */

.globl swtch
swtch:
        # 保存当前上下文到old结构体 (a0指向)
        # struct context {
        #   uint64 ra;   // offset 0
        #   uint64 sp;   // offset 8
        #   uint64 s0;   // offset 16
        #   uint64 s1;   // offset 24
        #   ...
        # };
        
        sd ra, 0(a0)      # 保存返回地址
        sd sp, 8(a0)      # 保存栈指针
        sd s0, 16(a0)     # 保存s0
        sd s1, 24(a0)     # 保存s1
        sd s2, 32(a0)     # 保存s2
        sd s3, 40(a0)     # 保存s3
        sd s4, 48(a0)     # 保存s4
        sd s5, 56(a0)     # 保存s5
        sd s6, 64(a0)     # 保存s6
        sd s7, 72(a0)     # 保存s7
        sd s8, 80(a0)     # 保存s8
        sd s9, 88(a0)     # 保存s9
        sd s10, 96(a0)    # 保存s10
        sd s11, 104(a0)   # 保存s11

        # 从new结构体恢复上下文 (a1指向)
        ld ra, 0(a1)      # 恢复返回地址 -> ret后跳转到这里
        ld sp, 8(a1)      # 恢复栈指针 -> 使用新的栈
        ld s0, 16(a1)     # 恢复s0
        ld s1, 24(a1)     # 恢复s1
        ld s2, 32(a1)     # 恢复s2
        ld s3, 40(a1)     # 恢复s3
        ld s4, 48(a1)     # 恢复s4
        ld s5, 56(a1)     # 恢复s5
        ld s6, 64(a1)     # 恢复s6
        ld s7, 72(a1)     # 恢复s7
        ld s8, 80(a1)     # 恢复s8
        ld s9, 88(a1)     # 恢复s9
        ld s10, 96(a1)    # 恢复s10
        ld s11, 104(a1)   # 恢复s11
        
        # 返回到新上下文的ra地址
        # 实际上是"返回"到另一个执行流
        ret

