# kernel/entry.S
# RISC-V 最小启动汇编代码
# 参考 xv6 但大幅简化

.section .text.entry
.global _entry
_entry:
    # 为什么第一条指令是设置栈指针？
    # 答：因为后续代码（包括清零BSS和调用C函数）都需要使用栈。
    # C函数调用约定需要栈来保存局部变量、函数参数和返回地址。
    # 如果不先设置栈，调用C函数会导致栈溢出或访问非法内存。
    
    # 调试：输出启动标记 'S'
    # 保存UART基地址到t2，避免与后续代码冲突
    li t2, 0x10000000  # UART基地址
    li t1, 'S'         # 启动标记
    sb t1, 0(t2)       # 输出字符S表示启动
    
    # 设置栈指针
    # la sp, stack0 中的stack0在链接脚本中定义（见kernel.ld）
    # stack0是BSS段中的一个数组，用于为每个CPU核心提供栈空间
    # 在单核系统中，我们简化为直接使用stack_top
    la sp, stack_top
    
    # 调试：输出栈设置完成标记 'P'
    li t1, 'P'         # 栈设置完成标记
    sb t1, 0(t2)
    
    # 为什么要清零BSS段？
    # 答：BSS段存放未初始化的全局变量和静态变量，C标准要求它们初始值为0。
    # 如果不清零，这些变量会包含内存中的随机垃圾数据，导致程序行为不可预期。
    # 在裸机系统中，没有操作系统来清零BSS，必须手动清零。
    
    # 清零BSS段
    # 使用链接脚本中定义的符号：_bss_start 和 _bss_end
    la t0, _bss_start  # BSS段起始地址
    la t1, _bss_end    # BSS段结束地址
    
bss_clear_loop:
    beq t0, t1, bss_clear_done  # 如果 t0 == t1，说明已经清零完成
    sw zero, 0(t0)              # 将4字节清零
    addi t0, t0, 4              # 移动到下一个4字节
    j bss_clear_loop            # 继续循环
    
bss_clear_done:
    # 调试：输出BSS清零完成标记
    li t1, 'B'         # BSS清零完成标记
    sb t1, 0(t2)
    # 输出换行符，让后续输出在下一行
    li t1, '\n'        # 换行符
    sb t1, 0(t2)
    
    # 如何从汇编跳转到C函数？
    # 答：使用 call 或 jal 指令跳转到C函数。
    # call 是伪指令，会被汇编器转换为 jal ra, target
    # jal 会：
    #   1. 将返回地址（PC+4）保存到 ra 寄存器
    #   2. 跳转到目标地址
    # C函数返回时使用 ret 指令（即 jalr zero, 0(ra)）
    
    # 初始化物理内存管理器
    call pmm_init
    
    # 初始化内核页表
    call kvminit
    
    # 激活虚拟内存
    call kvminithart
    
    # 跳转到C主函数
    call main
    
    # main返回后，使用QEMU测试设备退出
    # 写入0x100000 (QEMU测试设备) 可以触发退出
    # 写入值: 0x5555 = 退出并返回代码0
    li t0, 0x100000    # QEMU测试设备地址
    li t1, 0x5555      # 退出代码
    sw t1, 0(t0)       # 写入退出代码，触发QEMU退出

