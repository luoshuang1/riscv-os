# Makefile for RISC-V OS

# 工具链前缀
TOOLCHAIN_PREFIX = riscv64-unknown-elf-

# 编译器
CC = $(TOOLCHAIN_PREFIX)gcc
AS = $(TOOLCHAIN_PREFIX)as
LD = $(TOOLCHAIN_PREFIX)ld
OBJCOPY = $(TOOLCHAIN_PREFIX)objcopy
OBJDUMP = $(TOOLCHAIN_PREFIX)objdump
NM = $(TOOLCHAIN_PREFIX)nm

# 架构和ABI选项（统一所有文件）
ARCH = rv64im
ABI = lp64

# 编译选项
CFLAGS = -Wall -Wextra -O2 -fno-omit-frame-pointer -ggdb
CFLAGS += -mcmodel=medany
CFLAGS += -ffreestanding -fno-common -nostdlib -mno-relax
CFLAGS += -march=$(ARCH) -mabi=$(ABI)
CFLAGS += -I.

# 汇编选项
ASFLAGS = -march=$(ARCH) -mabi=$(ABI)

# 链接选项
LDFLAGS = -z max-page-size=4096

# 源文件
KERNEL_SRC = kernel/main.c kernel/uart.c kernel/console.c kernel/printf.c \
             kernel/pmm.c kernel/vmm.c kernel/vm.c
KERNEL_ASM = kernel/entry.S

# 目标文件
KERNEL_OBJ = $(KERNEL_SRC:.c=.o) $(KERNEL_ASM:.S=.o)
KERNEL_ELF = kernel.elf
KERNEL_BIN = kernel.bin

# 默认目标
all: $(KERNEL_ELF)

# 链接生成ELF文件
$(KERNEL_ELF): $(KERNEL_OBJ) kernel/kernel.ld
	$(LD) $(LDFLAGS) -T kernel/kernel.ld -o $@ $(KERNEL_OBJ)
	$(OBJCOPY) -O binary $@ $(KERNEL_BIN)

# 编译C文件
%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

# 编译汇编文件
%.o: %.S
	$(CC) $(CFLAGS) -c $< -o $@

# 检查内存布局（任务4的验证方法）
check-layout: $(KERNEL_ELF)
	@echo "=== 内存布局 ==="
	$(OBJDUMP) -h $(KERNEL_ELF)
	@echo ""
	@echo "=== 符号信息 ==="
	$(NM) $(KERNEL_ELF) | grep -E "(start|end|text|stack|bss)" || true

# 运行QEMU
run: $(KERNEL_ELF)
	qemu-system-riscv64 -machine virt -bios none -kernel $(KERNEL_ELF) -nographic

# 调试
debug: $(KERNEL_ELF)
	qemu-system-riscv64 -machine virt -bios none -kernel $(KERNEL_ELF) -nographic -s -S

# 清理
clean:
	rm -f $(KERNEL_OBJ) $(KERNEL_ELF) $(KERNEL_BIN)

.PHONY: all check-layout run debug clean
