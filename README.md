# Task_Expand: 进程通信系统 IPC 扩展实验

## 实验简介

`task_expand` 对应《操作系统实践 A（2025-2026）》第 10 部分中 **项目 2：进程通信系统 IPC**。  
在前面实验已经完成 **进程管理、系统调用、文件系统** 的基础上，本扩展实验实现了一个较为完整的进程间通信子系统，包括：

- 管道（Pipe）：基于内核缓冲区的字节流通道；  
- 消息队列（Message Queue）：支持命名、FIFO 消息传递；  
- 信号量（Semaphore）：用于同步与互斥控制；  
- 共享内存（Shared Memory）：以 `key` 标识的高性能共享数据区域。  

内核实现位于 `kernel/ipc/ipc.c`，通过 Lab 8 的 IPC 测试入口进行统一测试。

## 目录结构（与本实验相关部分）

```text
task_expand/
├── kernel/
│   ├── ipc/
│   │   ├── ipc.c        # IPC 核心实现（消息队列、信号量、共享内存）
│   │   └── ipc.h        # IPC 内核接口声明
│   ├── main.c           # 包含 Lab 8 IPC 测试入口 lab8()
│   ├── ...              # 其他内核子系统（进程、内存、文件系统等）
├── user/                # 用户态程序与系统调用封装
├── test-xv6.py          # 测试脚本（可扩展自动化测试）
├── Makefile             # 构建脚本
├── report.md            # 本实验的详细实验报告
└── README.md            # 本说明文件
```

## 编译与运行

### 1. 编译

```bash
cd /home/luoshuang/riscv-os/task_expand
make
```

若编译成功，会生成内核镜像等目标文件。

### 2. 在 QEMU 中运行并进入测试菜单

```bash
cd /home/luoshuang/riscv-os/task_expand
make qemu
```

内核启动后，会出现统一的交互式测试菜单（与 task6/task7 风格一致），例如：

```text
=== Interactive Test Menu ===
 1. Run Lab 6 system call tests
 2. Run Lab 7 filesystem tests
 3. Run Lab 8 IPC tests
 4. Run all tests (Lab 6 + 7 + 8)
 0. Exit test harness
Select option>
```

- 输入 `3` 后回车：只运行 **Lab 8 IPC 测试**（本扩展实验的核心内容）；  
- 输入 `4`：运行 Lab 6 + 7 + 8 的全部测试；  
- 输入 `0`：退出测试框架并结束 QEMU。  

### 3. Lab 8 IPC 测试概览

根据你提供的实际运行结果，Lab 8 依次运行以下测试（均为 PASSED）：

1. **Test 1: IPC Creation and Destruction**  
   - 创建命名消息队列 `mq_test_0` ~ `mq_test_4`；  
   - 创建信号量 `sem_test_0` ~ `sem_test_4` 并关闭，验证创建/销毁与引用计数逻辑。  

2. **Test 2: Data Exchange**  
   - 使用消息队列 `data_test` 发送/接收多条字符串消息；  
   - 验证 FIFO 顺序与数据完整性（有 `Data integrity: OK` 输出）。  

3. **Test 3: Blocking and Wakeup Logic**  
   - 对初值为 0 的信号量进行 P/V 测试，验证阻塞/非阻塞行为；  
   - 对消息队列填满/清空，检查满队列发送、空队列接收时的阻塞与唤醒逻辑。  

4. **Test 4: Concurrency Stability**  
   - 快速多次执行消息队列和信号量操作，模拟并发场景；  
   - 检查是否保持数据一致性以及无明显死锁或崩溃。  

5. **Test 5: Resource Cleanup**  
   - 测试消息队列/信号量/共享内存在不再使用时的自动清理行为；  
   - 确认没有资源泄漏，摘要中显示 `Resource Cleanup: PASSED`。  

详细输出说明和截图建议可参考 `report.md` 的「测试与验证」部分。

## 如何阅读和扩展本实验

- 若想了解具体实现，可从 `kernel/ipc/ipc.c` 入手，依次阅读：  
  - 消息队列：`mq_create/mq_send/mq_recv`；  
  - 信号量：`sem_open/sem_wait/sem_post/sem_close`；  
  - 共享内存：`ipcinit/shm_get/shm_cleanup_process/shm_incref`。  

- 若想扩展功能，可以考虑：  
  - 为消息队列和信号量增加非阻塞和超时版本的系统调用；  
  - 为共享内存增加更丰富的 key 管理策略和访问控制；  
  - 在用户态实现更复杂的 IPC 模式（如生产者-消费者、多阶段流水线等）。  

## 常见问题（简要）

- **Q: 编译通过，但运行 `make qemu` 后没有看到 Lab 8 菜单？**  
  - **A**: 确认当前目录是 `task_expand`，且 `main.c` 中的交互式菜单代码已按要求更新，只展示 Lab 6/7/8 选项。  

- **Q: IPC 测试挂起或出现意外输出？**  
  - **A**: 重点检查 `ipc.c` 中的 `sleep/wakeup` 使用是否与锁配合正确，尤其是消息队列和信号量满/空时的处理逻辑。  

---

更多细节（技术设计、代码实现、思考题分析和运行截图）请参考本目录下的 `report.md`。  


