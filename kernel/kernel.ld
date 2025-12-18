/* kernel/kernel.ld
 * RISC-V 链接脚本
 * 参考 xv6 但大幅简化
 */

OUTPUT_ARCH(riscv)
ENTRY(_entry)

/* 
 * ENTRY(_entry) 的作用是什么？
 * 答：指定程序的入口点。当程序启动时，CPU会从ENTRY指定的符号处开始执行。
 * 链接器会将_entry符号的地址设置为程序的起始地址。
 */

SECTIONS
{
    /* 
     * 为什么代码段要放在0x80000000？
     * 答：在RISC-V中，0x80000000是常见的RAM起始地址。
     * QEMU等模拟器通常将物理内存映射到这个地址。
     * 对于64位系统，这个地址在虚拟地址空间中也是有效的。
     * xv6使用这个地址作为内核的加载地址。
     */
    . = 0x80000000;

    .text : {
        *(.text.entry)  /* 入口代码 */
        *(.text .text.*) /* 其他代码段 */
    }
    _etext = .;  /* 代码段结束地址 */

    .rodata : {
        *(.rodata .rodata.*)
    }

    .data : {
        *(.data .data.*)
    }
    _edata = .;  /* 数据段结束地址（BSS段开始） */

    .bss : {
        /* 
         * etext、edata、end 符号有什么用途？
         * 答：这些符号标记了各个段的边界，供C代码使用：
         * - etext: 代码段结束地址
         * - edata: 数据段结束地址（BSS段开始）
         * - end: BSS段结束地址（程序结束）
         * 这些符号常用于内存管理、调试、或确定程序大小。
         */
        _bss_start = .;
        *(.bss .bss.*)
        *(COMMON)
        _bss_end = .;
    }

    /* 栈空间定义 */
    /* stack0在BSS段中定义，为每个CPU核心提供栈空间 */
    /* 在单核系统中，我们只需要一个栈 */
    . = ALIGN(16);
    stack_bottom = .;
    . += 4096;  /* 4KB栈空间 */
    stack_top = .;
    
    /* 定义符号供C代码使用 */
    _end = .;    /* 程序结束地址 */
}

