#!/bin/bash
# 项目测试脚本

set -e  # 遇到错误立即退出

echo "=== Task4 项目测试 ==="
echo ""

# 检查工具链
echo "1. 检查工具链..."
if ! command -v riscv64-linux-gnu-gcc &> /dev/null; then
    echo "✗ 错误: 未找到 riscv64-linux-gnu-gcc"
    echo ""
    echo "请先安装工具链："
    echo "  sudo apt-get install gcc-riscv64-linux-gnu binutils-riscv64-linux-gnu"
    echo "或者运行: ./install_toolchain.sh"
    exit 1
fi
echo "✓ 工具链已安装: $(riscv64-linux-gnu-gcc --version | head -1)"

# 检查 QEMU
echo ""
echo "2. 检查 QEMU..."
if ! command -v qemu-system-riscv64 &> /dev/null; then
    echo "✗ 错误: 未找到 qemu-system-riscv64"
    echo "请安装: sudo apt-get install qemu-system-riscv64"
    exit 1
fi
echo "✓ QEMU 已安装: $(qemu-system-riscv64 --version | head -1)"

# 清理并编译
echo ""
echo "3. 清理旧文件..."
cd "$(dirname "$0")"
make clean > /dev/null 2>&1 || true
echo "✓ 清理完成"

echo ""
echo "4. 编译项目..."
if make 2>&1 | tee build.log; then
    echo ""
    echo "✓ 编译成功！"
    if [ -f kernel-qemu.elf ]; then
        echo "  生成文件: kernel-qemu.elf ($(du -h kernel-qemu.elf | cut -f1))"
    fi
else
    echo ""
    echo "✗ 编译失败，请查看 build.log 文件"
    exit 1
fi

# 显示编译信息
echo ""
echo "5. 编译信息:"
echo "   工具链: $(riscv64-linux-gnu-gcc --version | head -1)"
echo "   目标架构: RISC-V 64位"
echo "   CPU 核心数: 2"

echo ""
echo "=== 测试完成 ==="
echo ""
echo "要运行项目，请执行:"
echo "  make qemu"
echo ""
echo "要调试项目，请执行:"
echo "  终端1: make qemu-gdb"
echo "  终端2: riscv64-linux-gnu-gdb kernel-qemu.elf"
echo "         (gdb) target remote :1234"

