# 编译器设置
CC = riscv64-unknown-elf-gcc
LD = riscv64-unknown-elf-ld
CFLAGS = -mcmodel=medany -fno-pic -Wall -Iinclude -Ikernel -nostdlib -ffreestanding -fno-builtin
LDFLAGS = -T kernel/kernel.ld -nostdlib

# 目标文件列表
OBJS = \
    kernel/entry.o \
    kernel/main.o \
    kernel/uart.o \
    kernel/printf.o \
    kernel/console.o \
    kernel/string.o \
    kernel/sleep.o \
    kernel/sync/spinlock.o \
    kernel/lib/spinlock.o \
    kernel/trap/trap.o \
    kernel/trap/kernelvec.o \
    kernel/proc/proc.o \
    kernel/proc/swtch.o \
    kernel/syscall/syscall.o \
    kernel/syscall/sysproc.o \
    kernel/syscall/sysipc.o \
    kernel/ipc/ipc.o \
    kernel/mm/kalloc.o \
    kernel/mm/vm.o \
    kernel/mm/vm_demo.o

# 默认目标：编译并生成 kernel
all: kernel/kernel

# 编译规则：.S 和 .c 文件 -> .o 文件
%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# 链接规则：.o 文件 -> kernel
kernel/kernel: $(OBJS)
	$(LD) $(LDFLAGS) -o $@ $^

# 运行 QEMU
run: kernel/kernel
	qemu-system-riscv64 -machine virt -kernel kernel/kernel -nographic

# 清理生成的文件
clean:
	rm -f $(OBJS) kernel/kernel

.PHONY: all run clean