# Task7: 文件系统（Filesystem）

## 项目简介

`task7` 对应《操作系统实践 A（2025-2026）》中的 **第 9 部分：文件系统**。  
在之前已经完成中断、进程管理和系统调用的基础上，本任务实现了一个基于 xv6 思想的 **日志型文件系统**，包含：

- 块缓存（buffer cache）：减少磁盘 I/O 次数；  
- 写前日志（Write-Ahead Logging, WAL）：保证崩溃后一致性；  
- inode 与目录管理：支持普通文件、目录、设备文件；  
- 文件描述符层：为系统调用提供统一的 `open/read/write/close` 等接口。  

通过本任务，可以系统性地理解「从路径字符串到磁盘数据块」的完整路径。

## 功能特性

- **磁盘布局**（`fs.h` / `fs.c`）  
  - 引导块、超级块、日志区、inode 区、位图区、数据区；  
  - 超级块描述了整个文件系统的元数据（块数、inode 数、日志大小等）。  

- **块缓存与 I/O**（`bio.c`）  
  - `binit/bread/bwrite/brelse` 实现缓冲区缓存和 MRU 替换；  
  - 所有文件系统 I/O 通过 buffer cache 与 virtio 磁盘交互。  

- **写前日志**（`log.c`）  
  - `begin_op/end_op/log_write` 管理文件系统事务；  
  - `recover_from_log` 在启动时进行崩溃恢复。  

- **inode 与目录管理**（`fs.c`）  
  - `ialloc/iupdate/readi/writei/namei/nameiparent/dirlink/dirlookup` 等；  
  - 支持普通文件、目录、设备文件的基本操作。  

- **文件描述符层**（`file.c`）  
  - `fileread/filewrite/filestat/filedup/fileclose`；  
  - 抽象了普通文件、设备、管道三类对象。  

- **系统调用接口**（`sysfile.c`）  
  - `sys_read/sys_write/sys_close/sys_fstat/sys_link/sys_unlink/sys_open/sys_dup/...`；  
  - 用户态通过 `open/read/write/close` 等函数访问文件系统。  

## 目录结构（task7）

```text
task7/
├── kernel/
│   ├── fs/
│   │   ├── bio.c          # 块缓存
│   │   ├── fs.c           # inode + 目录 + 磁盘布局
│   │   ├── fs.h           # 文件系统磁盘格式定义
│   │   ├── file.c         # 文件描述符层
│   │   ├── file.h         # file/inode 结构定义
│   │   ├── log.c          # 写前日志系统
│   │   ├── pipe.c         # 管道实现
│   │   └── stat.h         # stat 结构定义
│   ├── syscall/           # 文件系统系统调用入口 (sysfile.c)
│   ├── main.c             # 启动与测试菜单 (包含 Lab7 测试入口)
│   └── ...                # 其他内核子系统
├── user/                  # 用户态程序与系统调用封装
├── test-xv6.py            # 自动化文件系统测试脚本
├── Makefile               # 构建脚本
├── report.md              # 实验报告（本任务）
└── README.md              # 本说明
```

## 编译与运行

### 编译

```bash
cd /home/luoshuang/riscv-os/task7
make
```

如无错误，将生成内核镜像和相关目标文件。

### 运行（QEMU）

```bash
cd /home/luoshuang/riscv-os/task7
make qemu
```

启动后会看到统一的交互式测试菜单（与 task6 相同风格）：  

```text
=== Interactive Test Menu ===
 1. Run Lab 6 system call tests
 2. Run Lab 7 filesystem tests
 3. Run Lab 8 IPC tests
 4. Run all tests (Lab 6 + 7 + 8)
 0. Exit test harness
Select option>
```

对于本任务，重点是 **Lab 7 文件系统测试**：

- 输入 `2` 后回车：运行 Lab 7 中的所有文件系统测试；  
- 如果只想运行 Lab 7 相关部分，可以在 Lab6/8 部分暂不关注输出。  

要退出测试框架，输入 `0` 即可。

## Lab 7 测试概览

根据你提供的实际运行结果，Lab 7 包含以下测试（均显示 `[PASS]`）：

1. **Test 1: Filesystem Integrity**  
   - 测试文件创建/写入/读取/删除；  
   - 验证块缓存、日志系统、inode 与目录操作是否协同工作。  

2. **Test 2: Concurrent File Access**  
   - 多进程并发创建/删除文件；  
   - 检查锁与日志机制在并发场景下的正确性。  

3. **Test 3: Crash Recovery**  
   - 模拟崩溃场景，重启后使用日志重放恢复一致状态；  
   - 验证写前日志的原子性和幂等性。  

4. **Test 4: Filesystem Performance**  
   - 对比大量小文件和单个大文件的性能；  
   - 输出两种场景下的周期数，分析元数据开销与顺序 I/O 吞吐量。  

> 更详细的测试过程与分析请参考 `report.md` 的「测试与验证」部分。

## 调试建议

### 使用 GDB 观察文件系统行为

```bash
cd /home/luoshuang/riscv-os/task7
make qemu-gdb
```

在另一个终端中：

```bash
riscv64-unknown-elf-gdb kernel-qemu
(gdb) target remote :25000
(gdb) b fsinit          # 文件系统初始化
(gdb) b ialloc          # inode 分配
(gdb) b writei          # 数据块写入
(gdb) b log_write       # 日志记录
(gdb) c
```

可以逐步跟踪：  
- `open` / `create` 调用如何从路径解析到 inode；  
- `write` 如何通过 `filewrite` → `writei` → `log_write` 落到磁盘；  
- 系统重启时 `recover_from_log` 的执行情况。  

### 常见问题排查

- **文件系统初始化失败（panic: invalid file system）**  
  - 检查是否正确生成和挂载 `fs.img`；  
  - 确保超级块的 magic 与布局参数正确。  

- **运行 Lab 7 时出现挂起或死锁**  
  - 优先怀疑日志空间耗尽或 `begin_op/end_op` 成对使用问题；  
  - 可在 `log.c` 中增加调试输出，观察 outstanding 和 `lh.n`。  

- **并发访问测试失败或出现 panic**  
  - 检查 inode/目录的锁使用是否正确（`ilock/iunlock`）；  
  - 检查是否对 “`.`”/“`..`” 做了保护（unlink 时）。  

## 与其它任务的关系

- **依赖 task5/task6**：  
  - 进程管理和系统调用子系统必须正确工作，文件系统系统调用才能被正常调用；  
  - `open/read/write/close` 等系统调用通过 task6 中的分发逻辑进入 `sysfile.c`。  

- **为扩展项目打基础**：  
  - 许多扩展实验（如日志优化、大文件支持、崩溃恢复增强等）都构建在当前文件系统之上。  

## 参考资料

- 《操作系统实践 A（2025-2026）》第 9 部分：文件系统  
- xv6-riscv 源码的 `kernel/fs.c`、`kernel/file.c`、`kernel/bio.c`、`kernel/log.c`  
- 《操作系统概念》第 13–14 章（文件系统接口与实现）  

---

更详细的技术设计、实现细节和测试分析，请查看本目录下的 `report.md`。  


