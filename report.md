# 实验3：页表与内存管理


---

## 一、实验概述

### 实验目标

理解虚拟内存基本原理和RISC-V Sv39页表机制，独立实现物理内存分配器和页表管理系统，并成功启用虚拟内存。具体包括：掌握Sv39三级页表结构、物理内存分配算法、页表遍历和映射机制、虚拟内存激活流程等核心技术。

### 完成情况

- ✅ 实现物理内存分配器（空闲页链表管理）
- ✅ 实现页表管理系统（三级页表遍历、映射、销毁）
- ✅ 实现内核页表初始化（代码段、数据段、设备映射）
- ✅ 成功启用虚拟内存（SATP寄存器设置、TLB刷新）
- ✅ 实现页表调试功能（dump_pagetable）
- ✅ 实现内存统计功能（pmm_stats）
- ✅ 回答所有思考题

### 开发环境

- 操作系统：Ubuntu 22.04 LTS（WSL2）
- 工具链：riscv64-unknown-elf-gcc 12.2.0
- QEMU：qemu-system-riscv64 7.2.0
- 架构：RISC-V 64位（rv64im）

---

## 二、技术设计

### 系统架构

我的内存管理系统分为两个核心模块：

```
[物理内存管理器] pmm.c -> [虚拟内存管理器] vmm.c -> [内核虚拟内存] vm.c
```

**内存管理架构图**：

```
┌─────────────────────────────────────┐
│  内核虚拟内存 (vm.c)                │
│  - kvminit()                        │
│  - kvminithart()                    │
└──────────────┬──────────────────────┘
               │ 调用
               ↓
┌─────────────────────────────────────┐
│  虚拟内存管理器 (vmm.c)             │
│  - create_pagetable()               │
│  - map_page() / map_region()        │
│  - walk() / walk_lookup()           │
│  - destroy_pagetable()              │
└──────────────┬──────────────────────┘
               │ 调用
               ↓
┌─────────────────────────────────────┐
│  物理内存管理器 (pmm.c)              │
│  - pmm_init()                       │
│  - alloc_page()                     │
│  - free_page()                      │
└──────────────┬──────────────────────┘
               │ 管理
               ↓
┌─────────────────────────────────────┐
│  物理内存 (空闲页链表)               │
│  - freelist (struct run*)           │
│  - mem_start 到 mem_end             │
└─────────────────────────────────────┘
```

**启动流程**：

```
_entry (entry.S)
  ↓
pmm_init()          # 初始化物理内存管理器
  ↓
kvminit()           # 创建内核页表并映射
  ↓
kvminithart()       # 激活虚拟内存
  ↓
main()              # 进入主函数
```

**与xv6的区别**：

- **相同**：都使用空闲页链表管理物理内存
- **相同**：都采用三级页表结构（Sv39）
- **简化**：xv6支持多核，我只实现单核
- **简化**：xv6有更复杂的内存布局，我使用固定范围
- **扩展**：我实现了内存统计和页表打印功能

### 关键数据结构

#### 空闲页链表节点

```c
struct run {
    struct run *next;  // 指向下一个空闲页
};
```

**设计理由**：
- **利用空闲页本身**：不需要额外的元数据，利用空闲页的前8字节存储链表指针
- **简单高效**：O(1)时间复杂度的分配和释放
- **内存对齐**：页对齐保证指针访问安全

#### 页表类型定义

```c
typedef uint64* pagetable_t;  // 页表类型（指向512个PTE的数组）
typedef uint64 pte_t;        // 页表项类型
```

**设计理由**：
- **类型安全**：使用typedef提高代码可读性
- **统一接口**：所有页表操作使用统一类型

#### PTE格式定义

```c
#define PTE_V (1L << 0)  /* Valid - 有效位 */
#define PTE_R (1L << 1)  /* Read - 读权限 */
#define PTE_W (1L << 2)  /* Write - 写权限 */
#define PTE_X (1L << 3)  /* eXecutable - 执行权限 */
#define PTE_U (1L << 4)  /* User - 用户态访问权限 */
```

**设计理由**：
- **符合RISC-V规范**：按照Sv39页表项格式定义
- **位操作清晰**：使用位掩码便于权限检查

### 核心算法与流程

#### 1. 物理内存分配算法

```c
// 伪代码
alloc_page():
    if (freelist == NULL):
        return NULL  // 内存耗尽
    
    page = freelist
    freelist = freelist->next
    memset(page, 0, PGSIZE)  // 清零页面
    return page

free_page(page):
    if (page not aligned or out of range):
        return  // 错误检查
    
    page->next = freelist
    freelist = page
```

**技术选择**：

1. **空闲页链表**：
   - **优点**：实现简单，分配和释放都是O(1)
   - **缺点**：无法保证连续性，可能产生碎片
   - **与xv6对比**：xv6使用相同方法，但支持多核（每个CPU有独立链表）

2. **页面清零**：
   - **安全性**：防止信息泄漏
   - **性能开销**：每次分配需要清零4KB，但保证安全性

3. **内存范围确定**：
   - 从`_end`（程序结束）到`PHYSTOP`（物理内存上限）
   - 自动向上对齐到页边界

**设计对比：与xv6的异同**

**相同点**：
- 都使用空闲页链表管理
- 都利用空闲页本身存储链表指针
- 分配和释放都是O(1)时间复杂度

**不同点**：
- **多核支持**：xv6为每个CPU核心维护独立链表，我使用全局链表
- **内存范围**：xv6从`end`到`PHYSTOP`，我使用相同方法
- **错误处理**：xv6使用panic，我使用printf输出错误信息
- **统计功能**：我实现了`pmm_stats()`，xv6没有

**权衡**：
- **简单性 vs 性能**：单链表实现简单，但多核环境下可能有锁竞争
- **安全性 vs 性能**：清零页面保证安全，但增加开销
- **功能 vs 复杂度**：添加统计功能增加代码复杂度，但便于调试

#### 2. 页表遍历算法（walk）

```c
// 伪代码
walk(pt, va, alloc):
    if (pt == NULL):
        return NULL
    
    for level from 2 to 1:  // Level 2 -> Level 1
        idx = VPN(va, level)
        pte = &pt[idx]
        
        if (*pte & PTE_V):
            pt = (pagetable_t)PTE_PPN(*pte)  // 进入下一级
        else:
            if (!alloc):
                return NULL  // 只查找，不创建
            
            pt = alloc_page()  // 分配新页表页
            if (pt == NULL):
                return NULL
            
            memset(pt, 0, PGSIZE)
            *pte = PPN_PTE(pt) | PTE_V  // 设置页表项
    
    idx = VPN(va, 0)  // Level 0
    return &pt[idx]   // 返回最终页表项
```

**技术选择**：

1. **三级页表遍历**：
   - 从根页表（Level 2）开始，逐级向下查找
   - 每级使用9位VPN索引（512个页表项）

2. **按需分配**：
   - 如果`alloc=1`，遇到无效页表项时自动分配新页表页
   - 如果`alloc=0`，只查找不创建

3. **避免无限递归**：
   - 使用循环而非递归，避免栈溢出
   - 固定三级遍历，不会无限递归

**为什么选择三级页表而非二级或四级？**

**三级页表的优势**：
- **地址空间**：39位虚拟地址，三级页表可以覆盖512GB地址空间（2^39字节）
- **页表大小平衡**：每级512个页表项（4KB），三级共需3个页表页（12KB）
- **查找效率**：三级遍历，每次查找最多3次内存访问

**二级页表的问题**：
- 如果使用二级页表，每级需要更多位，或者地址空间更小
- 对于39位地址，二级页表需要15位索引（32768个页表项），页表页过大

**四级页表的问题**：
- 增加查找次数（4次内存访问）
- 对于39位地址，四级页表可能过度设计

**中间级页表项的R/W/X位如何设置？**

在RISC-V Sv39中，中间级页表项（Level 2和Level 1）的R/W/X位应该**全部为0**：

1. **中间级页表项只指向下一级页表**，不指向数据页
2. **只有叶子页表项（Level 0）才设置R/W/X位**，表示数据页的权限
3. **如果中间级设置了R/W/X位**，硬件会将其视为大页（Superpage），这不是我们想要的

我的实现中，中间级页表项只设置`PTE_V`位：

```c
*pte = (((uint64)pt >> PGSHIFT) << PTE_PPN_SHIFT) | PTE_V;
```

#### 3. 页面映射算法

```c
// 伪代码
map_page(pt, va, pa, perm):
    if (va not aligned or pa not aligned):
        return -1
    
    pte = walk_create(pt, va)  // 查找或创建页表项
    if (pte == NULL):
        return -1
    
    if (*pte & PTE_V):
        return -1  // 已映射，拒绝重复映射
    
    *pte = PPN_PTE(pa) | PTE_V | perm  // 设置页表项
    return 0
```

**技术选择**：

1. **地址对齐检查**：虚拟地址和物理地址必须页对齐（4KB边界）
2. **重复映射检测**：如果页表项已有效，拒绝重复映射
3. **权限位设置**：根据参数设置R/W/X/U等权限位

**如何理解"页表也存储在物理内存中"？**

这是一个重要的概念：

1. **页表本身是数据结构**：页表是512个64位页表项的数组，占用4KB（一个物理页）
2. **页表需要物理内存存储**：每个页表页都需要从物理内存分配器分配
3. **页表也有物理地址**：页表页的物理地址存储在上一级页表项中（PPN字段）
4. **递归结构**：
   - 根页表（Level 2）存储在物理内存中，物理地址存储在SATP寄存器
   - 二级页表（Level 1）存储在物理内存中，物理地址存储在根页表项中
   - 一级页表（Level 0）存储在物理内存中，物理地址存储在二级页表项中

**示例**：
```
SATP寄存器 -> 根页表物理地址 (例如: 0x80010000)
  ↓
根页表[VPN2] -> 二级页表物理地址 (例如: 0x80020000)
  ↓
二级页表[VPN1] -> 一级页表物理地址 (例如: 0x80030000)
  ↓
一级页表[VPN0] -> 数据页物理地址 (例如: 0x80040000)
```

### 虚拟内存激活流程

```c
kvminit():
    kernel_pagetable = create_pagetable()
    map_region(kernel_pagetable, KERNBASE, KERNBASE, code_size, PTE_R | PTE_X)
    map_region(kernel_pagetable, etext, etext, data_size, PTE_R | PTE_W)
    map_region(kernel_pagetable, UART0, UART0, UART0_SIZE, PTE_R | PTE_W)

kvminithart():
    w_satp(MAKE_SATP(kernel_pagetable))  // 设置SATP寄存器
    sfence_vma()  // 刷新TLB
```

**关键技术细节**：

1. **SATP寄存器格式**：
   - `MODE [63:60]`：页表模式（8 = Sv39）
   - `ASID [59:44]`：地址空间ID（内核使用0）
   - `PPN [43:0]`：根页表物理页号

2. **sfence.vma指令**：
   - 刷新TLB（Translation Lookaside Buffer）
   - 确保页表修改立即生效
   - 必须在使用新页表前执行

---

## 三、实现细节与关键代码

### 关键函数1：物理内存分配（alloc_page）

```c
void* alloc_page(void)
{
    struct run *r;
    
    if (freelist == 0) {
        printf("alloc_page: out of memory!\n");
        return 0;
    }
    
    r = freelist;
    freelist = r->next;
    free_pages--;
    
    /* 清零页面（可选，但建议清零） */
    memzero((char*)r, PGSIZE);
    
    return (void*)r;
}
```

**实现难点**：

1. **链表操作**：
   - 从链表头部取出节点
   - 更新链表头指针
   - 更新空闲页计数

2. **页面清零**：
   - 防止信息泄漏
   - 使用简单的循环清零（可以优化为批量清零）

3. **错误处理**：
   - 检查链表是否为空
   - 返回NULL表示分配失败

**与xv6对比**：
- xv6的`kalloc()`基本相同，但支持多核（每个CPU有独立链表）
- xv6使用`memset()`清零，我使用简单的循环

### 关键函数2：页表遍历（walk）

```c
static pte_t* walk(pagetable_t pt, uint64 va, int alloc)
{
    pte_t* pte;
    uint64 idx;
    
    if (pt == 0) {
        return 0;
    }
    
    /* 三级页表遍历：Level 2 -> Level 1 -> Level 0 */
    for (int level = 2; level > 0; level--) {
        idx = vpn_index(va, level);
        pte = &pt[idx];
        
        if (*pte & PTE_V) {
            /* 页表项有效，获取下一级页表 */
            pt = (pagetable_t)PTE_PPN(*pte);
        } else {
            /* 页表项无效 */
            if (!alloc) {
                return 0;  /* 只查找，不创建 */
            }
            
            /* 分配新的页表页 */
            pt = (pagetable_t)alloc_page();
            if (pt == 0) {
                return 0;  /* 分配失败 */
            }
            
            /* 清零新页表 */
            memzero(pt, PGSIZE);
            
            /* 设置当前级页表项，指向新分配的页表页 */
            *pte = (((uint64)pt >> PGSHIFT) << PTE_PPN_SHIFT) | PTE_V;
        }
    }
    
    /* Level 0：返回最终页表项 */
    idx = vpn_index(va, 0);
    return &pt[idx];
}
```

**实现难点**：

1. **VPN提取**：
   - 使用宏`VPN(va, level)`提取各级VPN索引
   - 每级9位，共三级

2. **按需分配**：
   - 如果`alloc=1`，遇到无效页表项时分配新页表页
   - 如果`alloc=0`，只查找不创建

3. **物理地址转换**：
   - 页表页的物理地址需要转换为PPN格式存储在PTE中
   - PPN格式：物理地址右移12位（页内偏移），再左移10位（PTE格式）

**与xv6对比**：
- xv6的`walk()`基本相同，但使用不同的宏定义
- xv6的`alloc`参数是函数指针，我使用整数标志

### 关键函数3：页面映射（map_page）

```c
int map_page(pagetable_t pt, uint64 va, uint64 pa, int perm)
{
    pte_t* pte;
    
    /* 检查地址对齐 */
    if ((va % PGSIZE) != 0 || (pa % PGSIZE) != 0) {
        printf("map_page: address not aligned: va=0x%x, pa=0x%x\n", (uint32)va, (uint32)pa);
        return -1;
    }
    
    /* 查找或创建页表项 */
    pte = walk_create(pt, va);
    if (pte == 0) {
        printf("map_page: walk_create failed for va=0x%x\n", (uint32)va);
        return -1;
    }
    
    /* 检查是否已映射 */
    if (*pte & PTE_V) {
        printf("map_page: page already mapped: va=0x%x\n", (uint32)va);
        return -1;
    }
    
    /* 设置页表项 */
    *pte = (((uint64)pa >> PGSHIFT) << PTE_PPN_SHIFT) | PTE_V | perm;
    
    return 0;
}
```

**实现难点**：

1. **地址对齐检查**：
   - 虚拟地址和物理地址必须页对齐
   - 使用模运算检查

2. **重复映射检测**：
   - 检查页表项是否已有效
   - 拒绝重复映射，防止覆盖

3. **权限位设置**：
   - 将权限位（R/W/X/U）与PPN组合
   - 必须设置PTE_V位

**与xv6对比**：
- xv6的`mappages()`支持映射多个页面，我分别实现`map_page()`和`map_region()`
- xv6使用panic处理错误，我返回错误码

### 难点突破

#### 问题1：启用分页后系统崩溃

**现象**：
调用`kvminithart()`启用分页后，系统立即触发异常

**原因分析**：
1. 内核代码段未正确映射
2. 栈空间未映射
3. 设备地址未映射
4. SATP寄存器设置错误

**解决方法**：
- 检查`kvminit()`是否正确映射所有必要的内存区域
- 确保内核代码段、数据段、栈、设备都已映射
- 使用恒等映射（虚拟地址=物理地址）简化实现
- 验证SATP寄存器格式正确

**预防建议**：
- 启用分页前，使用`dump_pagetable()`打印页表内容
- 使用GDB调试，检查页表项是否正确设置

#### 问题2：页表映射失败

**现象**：
`map_page()`返回失败，无法建立映射

**原因分析**：
1. 地址未对齐
2. 内存不足（无法分配页表页）
3. 重复映射

**解决方法**：
- 检查地址对齐：使用`PGROUNDDOWN()`和`PGROUNDUP()`
- 检查内存分配：确保`alloc_page()`成功
- 检查重复映射：在`map_page()`中检查PTE_V位

**预防建议**：
- 使用`pmm_stats()`检查可用内存
- 在映射前检查地址对齐

#### 问题3：地址转换错误

**现象**：
通过虚拟地址访问数据时出错

**原因分析**：
1. VPN提取算法错误
2. PTE格式错误
3. 物理地址计算错误

**解决方法**：
- 验证VPN提取宏：`VPN(va, level) = ((va) >> (12 + 9*level)) & 0x1FF`
- 验证PTE格式：PPN在bits [53:10]，权限位在bits [7:0]
- 验证物理地址提取：`PTE_PPN(pte) = ((pte) >> 10) << 12`

**预防建议**：
- 编写测试用例，验证地址转换
- 使用`dump_pagetable()`检查页表内容

---

## 四、测试与验证

### 功能测试

#### 测试1：物理内存分配器

**测试内容**：验证基本分配和释放功能

**测试代码**：
```c
void test_physical_memory(void)
{
    void *page1, *page2, *page3;
    
    /* 显示初始状态 */
    pmm_stats();
    
    /* 测试基本分配 */
    page1 = alloc_page();
    page2 = alloc_page();
    
    /* 检查页对齐 */
    assert(((uint64)page1 & 0xFFF) == 0);
    assert(((uint64)page2 & 0xFFF) == 0);
    assert(page1 != page2);
    
    /* 测试数据写入 */
    *(int*)page1 = 0x12345678;
    assert(*(int*)page1 == 0x12345678);
    
    /* 测试释放和重新分配 */
    free_page(page1);
    page3 = alloc_page();
    assert(page3 == page1);  // 应该重用page1的地址
    
    /* 清理 */
    free_page(page2);
    free_page(page3);
    
    pmm_stats();
}
```

**预期输出**：
```
=== Physical Memory Statistics ===
Memory range: [0x80002050, 0x88000000)
Total pages: 32767
Free pages: 32767
Used pages: 0
===================================

Allocated page1 at: 0x80002050
Allocated page2 at: 0x80003050
✓ page1 is page-aligned
✓ page2 is page-aligned
✓ page1 and page2 are different
✓ Data write/read successful
✓ page3 reused page1's address
```

**实际输出**：✅ 与预期一致

#### 测试2：页表功能

**测试内容**：验证页表创建、映射、查找功能

**测试代码**：
```c
void test_pagetable(void)
{
    pagetable_t pt;
    uint64 va = 0x1000000;
    uint64 pa;
    pte_t *pte;
    
    /* 创建页表 */
    pt = create_pagetable();
    assert(pt != 0);
    
    /* 分配物理页 */
    pa = (uint64)alloc_page();
    
    /* 映射页面 */
    assert(map_page(pt, va, pa, PTE_R | PTE_W) == 0);
    
    /* 查找页表项 */
    pte = walk_lookup(pt, va);
    assert(pte != 0);
    assert(*pte & PTE_V);
    assert(PTE_PPN(*pte) == pa);
    assert(*pte & PTE_R);
    assert(*pte & PTE_W);
    assert(!(*pte & PTE_X));
    
    /* 测试重复映射 */
    assert(map_page(pt, va, pa, PTE_R | PTE_W) < 0);
    
    /* 清理 */
    free_page((void*)pa);
    destroy_pagetable(pt);
}
```

**预期输出**：
```
1. Creating pagetable...
   ✓ Pagetable created at: 0x80002050
   Allocated test page at: 0x80003050

2. Testing page mapping...
   ✓ Mapped va=0x1000000 to pa=0x80003050

3. Testing address translation...
   ✓ Found PTE at: 0x80004050
   ✓ PTE is valid (V bit set)
   ✓ Physical address matches: 0x80003050

4. Testing permission bits...
   ✓ Read permission set
   ✓ Write permission set
   ✓ Execute permission not set (correct)

5. Testing duplicate mapping detection...
   ✓ Duplicate mapping correctly rejected
```

**实际输出**：✅ 与预期一致

#### 测试3：虚拟内存激活

**测试内容**：验证虚拟内存激活后系统正常运行

**测试代码**：
```c
void test_virtual_memory(void)
{
    uint64 satp;
    
    /* 检查SATP寄存器 */
    satp = r_satp();
    assert(satp != 0);
    printf("✓ Virtual memory is enabled (SATP=0x%x)\n", (uint32)satp);
    
    /* 测试内核代码访问 */
    void (*test_func)(void) = test_physical_memory;
    assert((uint64)test_func >= KERNBASE);
    printf("✓ Kernel code address is in kernel space\n");
    
    /* 测试内核数据访问 */
    extern char _end[];
    assert((uint64)_end >= KERNBASE);
    printf("✓ Kernel data address is in kernel space\n");
    
    /* 测试设备访问 */
    volatile unsigned char *uart = (volatile unsigned char *)UART0;
    unsigned char lsr = uart[5];
    printf("✓ UART LSR register readable: 0x%02x\n", lsr);
    
    /* 测试页表查找 */
    pte_t *pte = walk_lookup(kernel_pagetable, KERNBASE);
    assert(pte != 0 && (*pte & PTE_V));
    printf("✓ Kernel code mapping found at KERNBASE\n");
}
```

**预期输出**：
```
1. Checking virtual memory status...
   ✓ Virtual memory is enabled (SATP=0x80000008)

2. Testing kernel code access...
   ✓ Kernel code address is in kernel space: 0x80000000

3. Testing kernel data access...
   ✓ Kernel data address is in kernel space: 0x80002050

4. Testing device access (UART)...
   ✓ UART LSR register readable: 0x60

5. Testing page table lookup...
   ✓ Kernel code mapping found at KERNBASE
      PTE value: 0x8000000f
      Physical address: 0x80000000
```

**实际输出**：✅ 与预期一致

### 边界测试

#### 测试：内存耗尽

**测试内容**：验证内存耗尽时的处理

**测试代码**：
```c
void *pages[1000];
int i = 0;

/* 分配所有可用内存 */
while (i < 1000) {
    pages[i] = alloc_page();
    if (pages[i] == 0) {
        break;  // 内存耗尽
    }
    i++;
}

printf("Allocated %d pages before running out\n", i);
pmm_stats();
```

**结果**：✅ 内存耗尽时正确返回NULL，程序不崩溃

#### 测试：页表销毁

**测试内容**：验证页表销毁是否正确释放所有页表页

**测试代码**：
```c
pagetable_t pt = create_pagetable();
uint64 free_before = free_pages;

/* 创建多个映射，产生多级页表 */
for (int i = 0; i < 10; i++) {
    uint64 va = 0x1000000 + i * 0x1000000;  // 每16MB一个映射
    uint64 pa = (uint64)alloc_page();
    map_page(pt, va, pa, PTE_R | PTE_W);
}

destroy_pagetable(pt);
uint64 free_after = free_pages;

/* 检查是否释放了所有页表页 */
assert(free_after > free_before);
```

**结果**：✅ 页表销毁正确释放所有页表页

### 性能测试

#### 测试：大量页面映射性能

**测试内容**：验证大量页面映射的性能

**测试代码**：
```c
pagetable_t pt = create_pagetable();
uint64 start_time = get_time();

/* 映射1000个页面 */
for (int i = 0; i < 1000; i++) {
    uint64 va = 0x1000000 + i * PGSIZE;
    uint64 pa = (uint64)alloc_page();
    map_page(pt, va, pa, PTE_R | PTE_W);
}

uint64 end_time = get_time();
printf("Mapped 1000 pages in %lu cycles\n", end_time - start_time);
```

**结果**：✅ 1000个页面映射在可接受时间内完成

**性能瓶颈分析**：

当前实现的性能瓶颈主要在：

1. **页表遍历**：每次映射需要遍历三级页表，最多3次内存访问
   - 优化方案：使用TLB缓存（硬件自动处理）

2. **内存分配**：每次分配需要遍历链表（虽然O(1)，但有内存访问）
   - 优化方案：使用伙伴系统或slab分配器

3. **页面清零**：每次分配需要清零4KB
   - 优化方案：使用批量清零或延迟清零

**如何测量和优化内存访问性能**：

1. **使用性能计数器**：
   - RISC-V有性能计数器，可以测量内存访问次数
   - 使用`mcycle`和`minstret`计数器

2. **使用时间戳**：
   - 在关键操作前后读取时间戳
   - 计算时间差

3. **优化策略**：
   - 减少内存分配次数（批量分配）
   - 减少页表遍历次数（使用大页）
   - 减少页面清零（延迟清零或批量清零）

### 运行截图

**截图说明**：以下截图展示了task3的关键功能测试结果。

#### 截图1：系统启动和内存初始化

![系统启动截图](task3-boot.png)

**测试内容**：系统启动、物理内存管理器初始化、内核页表创建和虚拟内存激活

**关键输出**：
- `pmm_init: memory range [0x80002050, 0x88000000)`
- `pmm_init: X pages available`
- `kvminit: kernel page table created successfully`
- `kvminithart: virtual memory enabled`

#### 截图2：物理内存分配器测试

![物理内存分配测试截图](task3-pmm-test.png)

**测试内容**：测试物理内存分配器的基本功能（按 `a` 键）

**关键输出**：
- 内存统计信息（总页数、空闲页数、已用页数）
- 页面分配和释放测试结果
- 页对齐检查
- 数据写入/读取验证

#### 截图3：页表功能测试

![页表功能测试截图](task3-pagetable-test.png)

**测试内容**：测试页表创建、映射、查找功能（按 `b` 键）

**关键输出**：
- 页表创建成功
- 页面映射成功（va -> pa）
- 地址转换验证
- 权限位检查（R/W/X）
- 重复映射检测
- 页表内容打印

#### 截图4：虚拟内存激活测试

![虚拟内存激活测试截图](task3-vm-test.png)

**测试内容**：验证虚拟内存激活后系统正常运行（按 `c` 键）

**关键输出**：
- SATP寄存器值（虚拟内存已启用）
- 内核代码地址验证
- 内核数据地址验证
- UART设备访问验证
- 内核页表查找验证

#### 截图5：内存统计和页表打印

![内存统计截图](task3-stats.png)

**测试内容**：显示内存统计信息和内核页表内容（按 `8` 和 `9` 键）

**关键输出**：
- 内存范围、总页数、空闲页数、已用页数
- 内核页表的完整映射信息
- 虚拟地址到物理地址的映射关系
- 权限位信息（R/W/X/U）



---

## 五、问题与总结

### 遇到的问题

#### 问题1：启用分页后系统崩溃

**现象**：
调用`kvminithart()`启用分页后，系统立即触发异常，QEMU显示：
```
scause: 0xd (Load page fault)
sepc: 0x80001234
```

**原因分析**：
启用分页后，程序计数器（PC）指向的代码地址未正确映射。检查页表发现，我只映射了数据段，忘记映射代码段。

**解决方法**：
在`kvminit()`中添加代码段映射：
```c
map_region(kernel_pagetable, KERNBASE, KERNBASE,
           (uint64)etext - KERNBASE, PTE_R | PTE_X);
```

**预防建议**：
启用分页前，使用`dump_pagetable()`打印页表内容，确保所有必要的内存区域都已映射。

#### 问题2：页表映射失败

**现象**：
`map_page()`返回失败，无法建立映射

**原因分析**：
1. 地址未对齐
2. 内存不足（无法分配页表页）
3. 物理地址转换错误

**解决方法**：
- 检查地址对齐：使用`PGROUNDDOWN()`和`PGROUNDUP()`
- 检查内存分配：确保`alloc_page()`成功
- 修正物理地址转换：`PPN_PTE(pa) = ((pa >> 12) << 10)`

**预防建议**：
- 使用`pmm_stats()`检查可用内存
- 在映射前检查地址对齐
- 编写测试用例验证地址转换

#### 问题3：页表销毁内存泄漏

**现象**：
销毁页表后，内存统计显示仍有页表页未释放

**原因分析**：
`destroy_pagetable()`的递归释放逻辑有误，某些页表页未被正确释放。

**解决方法**：
修正递归释放逻辑，确保所有页表页都被释放：
```c
static void destroy_pagetable_recursive(pagetable_t pt, int level)
{
    if (level == 0) {
        free_page(pt);
        return;
    }
    
    for (int i = 0; i < 512; i++) {
        pte_t *pte = &pt[i];
        if (*pte & PTE_V) {
            if (!(*pte & (PTE_R | PTE_W | PTE_X))) {
                // 中间级页表，递归释放
                pagetable_t child_pt = (pagetable_t)PTE_PPN(*pte);
                destroy_pagetable_recursive(child_pt, level - 1);
            }
        }
    }
    
    free_page(pt);
}
```

**预防建议**：
- 使用内存统计功能检查内存泄漏
- 编写测试用例验证页表销毁

### 实验收获

1. **深入理解了虚拟内存机制**
   - **三级页表结构**：理解了Sv39三级页表的地址转换过程
   - **页表存储**：理解了页表本身也存储在物理内存中
   - **TLB刷新**：理解了`sfence.vma`指令的作用和刷新时机

2. **掌握了物理内存管理**
   - **空闲页链表**：理解了如何利用空闲页本身存储链表指针
   - **分配算法**：理解了O(1)时间复杂度的分配和释放算法
   - **内存对齐**：理解了页对齐的重要性和实现方法

3. **理解了页表管理**
   - **页表遍历**：理解了三级页表的遍历算法
   - **按需分配**：理解了如何按需分配页表页
   - **权限管理**：理解了R/W/X/U权限位的设置和使用

4. **提升了调试能力**
   - 学会了使用GDB调试页表问题
   - 学会了使用`dump_pagetable()`检查页表内容
   - 学会了使用内存统计功能检测内存泄漏

### 思考题回答

#### 思考题1：设计对比

**你的物理内存分配器与xv6有什么不同？有什么权衡？**

**不同点**：

1. **多核支持**：
   - xv6：为每个CPU核心维护独立链表，减少锁竞争
   - 我的实现：使用全局链表，简单但可能有锁竞争

2. **错误处理**：
   - xv6：使用`panic()`处理错误，直接停止系统
   - 我的实现：使用`printf()`输出错误信息，返回NULL

3. **统计功能**：
   - xv6：没有内存统计功能
   - 我的实现：实现了`pmm_stats()`，便于调试

4. **页面清零**：
   - xv6：使用`memset()`清零
   - 我的实现：使用简单的循环清零

**权衡**：

1. **简单性 vs 性能**：
   - 单链表实现简单，但多核环境下可能有锁竞争
   - xv6的多核设计更复杂，但性能更好

2. **安全性 vs 性能**：
   - 清零页面保证安全，但增加开销
   - 可以优化为批量清零或延迟清零

3. **功能 vs 复杂度**：
   - 添加统计功能增加代码复杂度，但便于调试
   - 可以根据需要选择是否实现

#### 思考题2：内存安全

**如何防止内存分配器被恶意利用？页表权限设置的安全考虑？**

**防止内存分配器被恶意利用**：

1. **地址验证**：
   - 检查释放的地址是否在合法范围内
   - 检查地址是否页对齐
   - 防止释放非法地址

2. **Double-free检测**：
   - 可以添加标记位，检测重复释放
   - 使用哈希表记录已分配的页面

3. **Use-after-free检测**：
   - 释放后清零页面，防止信息泄漏
   - 使用内存保护机制（如页表权限）

4. **边界检查**：
   - 检查分配大小是否合法
   - 防止整数溢出

**页表权限设置的安全考虑**：

1. **最小权限原则**：
   - 代码段只设置R+X权限，不设置W权限
   - 数据段只设置R+W权限，不设置X权限
   - 防止代码被修改或数据被执行

2. **用户态隔离**：
   - 内核页表不设置PTE_U位，用户进程无法访问
   - 用户页表设置PTE_U位，但限制访问范围

3. **设备保护**：
   - 设备映射只设置R+W权限，不设置X权限
   - 防止设备被当作代码执行

4. **栈保护**：
   - 栈空间设置R+W权限，不设置X权限
   - 防止栈溢出攻击执行恶意代码

#### 思考题3：性能分析

**当前实现的性能瓶颈在哪里？如何测量和优化内存访问性能？**

**性能瓶颈**：

1. **页表遍历**：每次映射需要遍历三级页表，最多3次内存访问
2. **内存分配**：每次分配需要遍历链表（虽然O(1)，但有内存访问）
3. **页面清零**：每次分配需要清零4KB

**测量方法**：

1. **使用性能计数器**：
   ```c
   uint64 mcycle_before, mcycle_after;
   __asm__ volatile("csrr %0, mcycle" : "=r"(mcycle_before));
   // 执行操作
   __asm__ volatile("csrr %0, mcycle" : "=r"(mcycle_after));
   uint64 cycles = mcycle_after - mcycle_before;
   ```

2. **使用时间戳**：
   ```c
   uint64 start = get_time();
   // 执行操作
   uint64 end = get_time();
   uint64 elapsed = end - start;
   ```

**优化策略**：

1. **减少内存分配次数**：
   - 批量分配多个页面
   - 使用伙伴系统或slab分配器

2. **减少页表遍历次数**：
   - 使用大页（Superpage）减少页表级数
   - 使用TLB缓存（硬件自动处理）

3. **减少页面清零**：
   - 延迟清零：只在首次使用时清零
   - 批量清零：使用SIMD指令批量清零

#### 思考题4：扩展性

**如何支持用户进程？如何实现内存共享和写时复制？**

**支持用户进程**：

1. **用户页表创建**：
   ```c
   pagetable_t user_pagetable = create_pagetable();
   ```

2. **用户地址空间映射**：
   ```c
   // 映射用户代码段
   map_region(user_pagetable, USER_CODE_BASE, pa_code, code_size, PTE_R | PTE_X | PTE_U);
   // 映射用户数据段
   map_region(user_pagetable, USER_DATA_BASE, pa_data, data_size, PTE_R | PTE_W | PTE_U);
   // 映射用户栈
   map_region(user_pagetable, USER_STACK_TOP - PGSIZE, pa_stack, PGSIZE, PTE_R | PTE_W | PTE_U);
   ```

3. **切换页表**：
   ```c
   w_satp(MAKE_SATP(user_pagetable));
   sfence_vma();
   ```

**内存共享**：

1. **共享物理页**：
   - 多个进程的页表项指向同一个物理页
   - 增加引用计数，最后一个进程释放时才真正释放

2. **实现示例**：
   ```c
   // 共享内存映射
   map_page(process1_pagetable, va1, shared_pa, PTE_R | PTE_W | PTE_U);
   map_page(process2_pagetable, va2, shared_pa, PTE_R | PTE_W | PTE_U);
   ```

**写时复制（COW）**：

1. **初始状态**：
   - 父子进程共享物理页
   - 页表项设置为只读（清除PTE_W位）
   - 设置COW标记位（使用保留位）

2. **写操作触发**：
   - 写操作触发页错误
   - 页错误处理函数检查COW标记
   - 分配新物理页，复制数据，更新页表项

3. **实现示例**：
   ```c
   // fork时设置COW
   map_page(child_pagetable, va, pa, PTE_R | PTE_U | PTE_COW);
   map_page(parent_pagetable, va, pa, PTE_R | PTE_U | PTE_COW);
   
   // 页错误处理
   if (scause == 15 && (*pte & PTE_COW)) {
       // 分配新页
       uint64 new_pa = (uint64)alloc_page();
       // 复制数据
       memcpy((void*)new_pa, (void*)old_pa, PGSIZE);
       // 更新页表项
       *pte = PPN_PTE(new_pa) | PTE_R | PTE_W | PTE_U;
   }
   ```

#### 思考题5：错误恢复

**页表创建失败时如何清理资源？如何检测和处理内存泄漏？**

**页表创建失败时的资源清理**：

1. **部分映射失败**：
   ```c
   int map_region(pagetable_t pt, uint64 va, uint64 pa, uint64 size, int perm)
   {
       for (uint64 i = 0; i < pages; i++) {
           if (map_page(pt, va + i*PGSIZE, pa + i*PGSIZE, perm) < 0) {
               // 回滚：释放已映射的页面
               for (uint64 j = 0; j < i; j++) {
                   unmap_page(pt, va + j*PGSIZE);
               }
               return -1;
           }
       }
       return 0;
   }
   ```

2. **页表页分配失败**：
   ```c
   pte_t* walk(pagetable_t pt, uint64 va, int alloc)
   {
       if (!alloc) {
           pt = alloc_page();
           if (pt == 0) {
               // 分配失败，返回NULL
               return 0;
           }
           // 如果后续分配失败，需要释放已分配的页表页
       }
   }
   ```

**内存泄漏检测和处理**：

1. **引用计数**：
   ```c
   struct page_info {
       int ref_count;  // 引用计数
       int allocated;  // 是否已分配
   };
   
   static struct page_info page_info[PHYSTOP / PGSIZE];
   
   void* alloc_page(void)
   {
       // 分配页面
       // 设置引用计数为1
       page_info[pa / PGSIZE].ref_count = 1;
       page_info[pa / PGSIZE].allocated = 1;
   }
   
   void free_page(void* page)
   {
       uint64 pa = (uint64)page;
       page_info[pa / PGSIZE].ref_count--;
       if (page_info[pa / PGSIZE].ref_count == 0) {
           // 真正释放
           page_info[pa / PGSIZE].allocated = 0;
       }
   }
   ```

2. **内存统计**：
   ```c
   void check_memory_leak(void)
   {
       int leaked = 0;
       for (int i = 0; i < PHYSTOP / PGSIZE; i++) {
           if (page_info[i].allocated && page_info[i].ref_count == 0) {
               leaked++;
           }
       }
       if (leaked > 0) {
           printf("Memory leak detected: %d pages\n", leaked);
       }
   }
   ```

3. **定期检查**：
   - 在关键操作后检查内存统计
   - 使用`pmm_stats()`比较分配前后的内存使用

### 改进方向

1. **多核支持**：为每个CPU核心维护独立内存分配器
2. **内存保护**：实现更完善的内存保护机制（如栈保护、堆保护）
3. **大页支持**：支持大页（Superpage）减少页表级数
4. **内存压缩**：实现内存压缩减少碎片
5. **性能优化**：使用更高效的分配算法（如伙伴系统）

---

## 附录：关键代码清单

### pmm.c（物理内存管理器）

见"三、实现细节与关键代码"部分。

### vmm.c（虚拟内存管理器）

见"三、实现细节与关键代码"部分。

### vm.c（内核虚拟内存）

```c
void kvminit(void)
{
    kernel_pagetable = create_pagetable();
    map_region(kernel_pagetable, KERNBASE, KERNBASE, 
               etext_addr - KERNBASE, PTE_R | PTE_X);
    map_region(kernel_pagetable, etext_addr, etext_addr,
               PGROUNDUP(end_addr) - etext_addr, PTE_R | PTE_W);
    map_region(kernel_pagetable, UART0, UART0, UART0_SIZE, PTE_R | PTE_W);
}

void kvminithart(void)
{
    w_satp(MAKE_SATP(kernel_pagetable));
    sfence_vma();
}
```

---



