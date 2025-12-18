#!/bin/bash
# RISC-V 工具链安装脚本

echo "=== 安装 RISC-V 工具链 ==="
echo ""

# 检查是否已有工具链
if command -v riscv64-linux-gnu-gcc &> /dev/null; then
    echo "✓ 工具链已安装: $(riscv64-linux-gnu-gcc --version | head -1)"
    exit 0
fi

echo "正在安装 RISC-V 64位 Linux GNU 工具链..."
echo "需要 sudo 权限，请输入密码："
echo ""

# 更新软件包列表
sudo apt-get update

# 安装工具链
sudo apt-get install -y \
    gcc-riscv64-linux-gnu \
    binutils-riscv64-linux-gnu \
    gdb-multiarch

# 验证安装
if command -v riscv64-linux-gnu-gcc &> /dev/null; then
    echo ""
    echo "✓ 安装成功！"
    echo "工具链版本:"
    riscv64-linux-gnu-gcc --version | head -1
    riscv64-linux-gnu-ld --version | head -1
    echo ""
    echo "QEMU 版本:"
    qemu-system-riscv64 --version | head -1
else
    echo ""
    echo "✗ 安装失败，请检查错误信息"
    exit 1
fi

