#!/usr/bin/env python3

"""
操作系统自动化测试脚本
功能：自动测试xv6操作系统，无需手动启动和输入命令
作者：操作系统课程设计
版本：v1.0

使用方法：
./test-xv6.py usertests     # 运行用户测试
./test-xv6.py -q usertests  # 运行快速用户测试
./test-xv6.py crash         # 运行崩溃测试
./test-xv6.py log           # 运行日志崩溃测试
"""

# 导入必要的Python标准库模块
import argparse    # 命令行参数解析
import os         # 操作系统接口
import inspect    # 运行时内省
import re         # 正则表达式
import signal     # 信号处理
import subprocess # 子进程管理
import sys        # 系统特定参数和函数
import time       # 时间相关功能
from subprocess import run  # 运行子进程的便捷函数

# 设置命令行参数解析器
parser = argparse.ArgumentParser(description="操作系统自动化测试工具")
parser.add_argument('testrex', help="测试名称或正则表达式，用于匹配要运行的测试")
parser.add_argument("-q", action='store_true', help="运行usertests的快速版本")
args = parser.parse_args()

class QEMU(object):
    """
    QEMU虚拟机管理类
    功能：管理QEMU虚拟机的启动、通信、监控和关闭
    提供与操作系统内核交互的接口
    """

    def __init__(self, reset=False):
        """
        初始化QEMU虚拟机实例
        参数：reset - 是否在启动前重新构建和重置系统
        """
        # 如果需要重置，先构建内核和文件系统
        if reset:
            self.build_xv6()    # 重新编译内核
            self.reset_fs()     # 重置文件系统镜像
        
        # 启动QEMU虚拟机进程
        qemu_command = ["make", "qemu"]  # 构建QEMU启动命令
        self.proc = subprocess.Popen(
            qemu_command,
            stdin=subprocess.PIPE,      # 标准输入管道，用于发送命令
            stdout=subprocess.PIPE,     # 标准输出管道，用于接收输出
            stderr=subprocess.STDOUT    # 将错误输出重定向到标准输出
        )
        
        # 初始化输出缓冲区
        self.output = ""                # 文本格式的输出
        self.outbytes = bytearray()     # 字节格式的输出
        
        # 等待系统启动
        time.sleep(1)

    def reset_fs(self):
        """
        重置文件系统镜像
        功能：删除旧的文件系统镜像并重新创建
        """
        try:
            run(["rm", "fs.img"], check=True)      # 删除旧的文件系统镜像
            run(["make", "fs.img"], check=True)    # 重新创建文件系统镜像
        except subprocess.CalledProcessError as e:
            print(f"文件系统重置失败，退出码: {e.returncode}")

    def build_xv6(self):
        """
        构建xv6内核
        功能：编译内核代码生成可执行文件
        """
        try:
            run(["make", "kernel/kernel"], check=True)  # 编译内核
        except subprocess.CalledProcessError as e:
            print(f"内核编译失败，退出码: {e.returncode}")

    def save_output(self):
        """
        保存测试输出到文件
        功能：将QEMU的输出保存到test-xv6.out文件中，便于调试
        """
        try:
            with open("test-xv6.out", "w") as f:
                f.write(self.output)  # 写入文本格式的输出
                f.close()
        except OSError as e:
            print(f"保存输出文件失败: {e}")     
        
    def cmd(self, c):
        """
        向QEMU发送命令
        功能：向运行中的操作系统发送命令字符串
        参数：c - 要发送的命令（字符串或字节）
        """
        if isinstance(c, str):
            c = c.encode('utf-8')  # 将字符串转换为UTF-8字节
        self.proc.stdin.write(c)   # 写入命令到标准输入
        self.proc.stdin.flush()    # 刷新缓冲区，确保命令立即发送
        
    def crash(self):
        """
        强制终止QEMU虚拟机
        功能：模拟系统崩溃，用于测试系统恢复能力
        """
        # 查找QEMU的子进程（实际的虚拟机进程）
        ps = run(['ps', '-opid', '--no-headers', '--ppid', str(self.proc.pid)], 
                stdout=subprocess.PIPE, encoding='utf8')
        kids = [int(line) for line in ps.stdout.splitlines()]
        
        if len(kids) == 0:
            print("未找到QEMU子进程")
            os.exit(1)
        
        print(f"终止QEMU进程: {kids[0]}")
        os.kill(kids[0], signal.SIGKILL)  # 发送SIGKILL信号强制终止

    def stop(self):
        """
        正常停止QEMU虚拟机
        功能：优雅地终止QEMU进程
        """
        self.proc.terminate()  # 发送SIGTERM信号终止进程

    def read(self):
        """
        读取QEMU输出
        功能：从QEMU的标准输出读取数据并更新内部缓冲区
        """
        buf = os.read(self.proc.stdout.fileno(), 4096)  # 读取最多4KB数据
        self.outbytes.extend(buf)  # 添加到字节缓冲区
        self.output = self.outbytes.decode("utf-8", "replace")  # 转换为文本

    def lines(self):
        """
        获取输出行列表
        功能：将输出文本按行分割并返回列表
        返回值：输出文本的行列表
        """
        return self.output.splitlines()

    def error(self):
        """
        处理测试错误
        功能：当测试失败时保存输出并退出程序
        """
        print("测试失败: 模式匹配失败")
        self.save_output()  # 保存输出用于调试
        self.stop()         # 停止QEMU
        sys.exit(1)         # 退出程序

    def match(self, *regexps, exit=True):
        """
        在输出中匹配正则表达式
        功能：在QEMU的输出中查找匹配指定正则表达式的行
        参数：*regexps - 要匹配的正则表达式列表
              exit - 如果未找到匹配是否退出程序
        返回值：(是否找到匹配, 最后匹配的行内容)
        """
        lines = self.lines()  # 获取所有输出行
        last = -1             # 最后匹配的行索引
        
        # 遍历所有行查找匹配
        for i, line in enumerate(lines):
            if any(re.match(r, line) for r in regexps):
                print(line)  # 打印匹配的行
                last = i     # 更新最后匹配的行索引
        
        # 如果未找到匹配且需要退出
        if last == -1 and exit:
            self.error()
        
        # 获取最后匹配的行内容
        matched_line = ""
        if last >= 0:
            matched_line = lines[last]
        
        return last >= 0, matched_line

    def monitor(self, *regexps, progress="", timeout):
        """
        监控输出直到匹配成功或超时
        功能：持续监控QEMU输出，等待匹配指定模式或超时
        参数：*regexps - 要匹配的目标正则表达式
              progress - 进度显示的正则表达式
              timeout - 超时时间（秒）
        """
        deadline = time.time() + timeout  # 计算截止时间
        
        while True:
            time.sleep(1)  # 每秒检查一次
            timeleft = deadline - time.time()  # 计算剩余时间
            
            # 检查是否超时
            if timeleft < 0:
                self.error()
            
            self.read()  # 读取新的输出
            
            # 检查是否匹配目标模式
            ok, _ = self.match(*regexps, exit=False)
            if ok:
                return  # 找到匹配，退出监控
            
            # 检查是否有进度更新
            ok, line = self.match(progress, exit=False)
            if ok:
                print(line)  # 打印进度信息

def crash_log():
    """
    日志崩溃测试
    功能：测试文件系统日志在系统崩溃时的恢复能力
    """
    q = QEMU(True)  # 启动QEMU并重置系统
    q.cmd("logstress f0 f1 f2 f3 f4 f5\n")  # 执行日志压力测试命令
    time.sleep(2)   # 等待测试运行
    q.crash()       # 强制崩溃系统
    q.stop()        # 停止QEMU

def recover_log():
    """
    日志恢复测试
    功能：测试系统重启后日志的恢复能力
    返回值：是否成功恢复
    """
    q = QEMU()      # 启动QEMU（不重置）
    time.sleep(2)   # 等待系统启动
    q.read()        # 读取输出
    
    # 检查是否显示恢复信息
    ok, _ = q.match('^recovering', exit=False)
    if ok:
        q.cmd("ls\n")       # 列出文件
        time.sleep(2)       # 等待命令执行
        q.read()            # 读取输出
        q.match('f5')       # 检查文件f5是否存在
    q.stop()                # 停止QEMU
    return ok

def forphan():
    """
    文件孤儿进程测试
    功能：测试文件系统在进程异常终止时的处理能力
    """
    q = QEMU(True)  # 启动QEMU并重置系统
    q.cmd("forphan\n")  # 执行文件孤儿测试命令
    time.sleep(5)    # 等待测试运行
    q.read()         # 读取输出
    q.match('wait')  # 等待特定状态
    q.crash()        # 强制崩溃系统
    q.stop()         # 停止QEMU

def dorphan():
    """
    目录孤儿进程测试
    功能：测试文件系统在目录操作异常终止时的处理能力
    """
    q = QEMU(True)  # 启动QEMU并重置系统
    q.cmd("dorphan\n")  # 执行目录孤儿测试命令
    time.sleep(5)    # 等待测试运行
    q.read()         # 读取输出
    q.match('wait')  # 等待特定状态
    q.crash()        # 强制崩溃系统
    q.stop()         # 停止QEMU

def recover_orphan():
    """
    孤儿进程恢复测试
    功能：测试系统重启后孤儿进程资源的回收能力
    """
    q = QEMU()       # 启动QEMU（不重置）
    time.sleep(2)    # 等待系统启动
    q.read()         # 读取输出
    q.match('^ireclaim')  # 检查资源回收信息
    q.stop()         # 停止QEMU

def test_log():
    """
    日志恢复测试套件
    功能：测试文件系统日志的崩溃恢复能力，最多尝试5次
    """
    print("测试日志恢复功能")
    for i in range(5):  # 最多尝试5次
        crash_log()     # 执行崩溃测试
        ok = recover_log()  # 尝试恢复
        if ok:
            print("日志恢复测试通过")
            return
        print(f"日志恢复尝试 {i+1} 失败")
    print("日志恢复测试失败")
    sys.exit(1)
    
def test_forphan():
    """
    文件孤儿进程恢复测试
    功能：测试文件孤儿进程的恢复能力
    """
    print("测试文件孤儿进程恢复")
    forphan()          # 执行文件孤儿测试
    recover_orphan()   # 测试恢复
    print("文件孤儿进程恢复测试通过")

def test_dorphan():
    """
    目录孤儿进程恢复测试
    功能：测试目录孤儿进程的恢复能力
    """
    print("测试目录孤儿进程恢复")
    dorphan()          # 执行目录孤儿测试
    recover_orphan()   # 测试恢复
    print("目录孤儿进程恢复测试通过")

def test_crash():
    """
    崩溃恢复测试套件
    功能：运行所有崩溃恢复相关的测试
    """
    test_log()      # 日志恢复测试
    test_forphan()  # 文件孤儿进程测试
    test_dorphan()  # 目录孤儿进程测试

def test_usertests(test=""):
    """
    用户测试套件
    功能：运行用户空间程序的测试
    参数：test - 特定的测试名称（可选）
    """
    timeout = 600  # 默认超时时间10分钟
    opt = ""       # 命令行选项
    
    # 根据参数设置测试选项和超时时间
    if args.q:  # 快速测试模式
        opt = " -q"
        timeout = 300  # 5分钟超时
    elif test != "":  # 特定测试
        opt += " " + test
    
    q = QEMU(True)  # 启动QEMU并重置系统
    q.cmd("usertests" + opt + "\n")  # 执行用户测试命令
    
    # 监控测试输出，等待"ALL TESTS PASSED"或超时
    q.monitor('^ALL TESTS PASSED', progress='test', timeout=timeout)
    q.stop()  # 停止QEMU

def main():
    """
    主函数
    功能：解析命令行参数，根据测试名称或正则表达式运行相应的测试
    """
    print(f"测试参数: {args}")  # 打印命令行参数
    rex = r'%s' % args.testrex  # 构建正则表达式
    
    # 获取所有以'test'开头的函数
    funcs = [(obj, name) for name, obj in inspect.getmembers(sys.modules[__name__]) 
             if (inspect.isfunction(obj) and name.startswith('test'))]
    
    none = True  # 标记是否找到匹配的测试函数
    
    # 遍历所有测试函数，查找匹配的测试
    for (f, n) in funcs:
        if re.search(rex, n):  # 如果函数名匹配正则表达式
            none = False       # 标记找到了匹配的测试
            f()                # 执行测试函数
    
    # 如果没有找到匹配的测试函数，运行用户测试
    if none:
        test_usertests(test=args.testrex)

# 程序入口点
if __name__ == "__main__":
    main()