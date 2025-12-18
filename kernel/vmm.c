/* kernel/vmm.c
 * 虚拟内存管理器实现
 * 参考 xv6 的 vm.c
 * 
 * 核心功能：
 * 1. 页表遍历（walk）
 * 2. 页面映射（mappages）
 * 3. 页表创建和销毁
 */

#include "vmm.h"
#include "pmm.h"
#include "riscv.h"

/* printf函数声明 */
extern void printf(const char *fmt, ...);

/* 简单的内存清零实现 */
static void memzero(void* s, uint64 n)
{
    char* p = (char*)s;
    for (uint64 i = 0; i < n; i++) {
        p[i] = 0;
    }
}

/* 内核页表 */
pagetable_t kernel_pagetable = 0;

/*
 * 从虚拟地址提取页表索引
 * level: 0, 1, 2 分别对应三级页表
 */
static inline uint64 vpn_index(uint64 va, int level)
{
    return VPN(va, level);
}

/*
 * 页表遍历函数（walk）
 * 
 * 功能：从根页表开始，逐级查找虚拟地址对应的页表项
 * 
 * 参数：
 *   pt: 根页表
 *   va: 虚拟地址
 *   alloc: 如果为1，遇到无效页表项时创建新的页表页
 * 
 * 返回：指向页表项的指针，如果失败返回0
 * 
 * 算法：
 * 1. 从根页表（Level 2）开始
 * 2. 提取当前级的VPN索引
 * 3. 检查页表项是否有效
 * 4. 如果无效且alloc=1，分配新页表页
 * 5. 进入下一级，重复步骤2-4
 * 6. 返回最终页表项指针
 */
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
            /* 注意：pt是物理地址，需要转换为PPN格式 */
            *pte = (((uint64)pt >> PGSHIFT) << PTE_PPN_SHIFT) | PTE_V;
        }
    }
    
    /* Level 0：返回最终页表项 */
    idx = vpn_index(va, 0);
    return &pt[idx];
}

/*
 * 查找页表项（不创建）
 */
pte_t* walk_lookup(pagetable_t pt, uint64 va)
{
    return walk(pt, va, 0);
}

/*
 * 查找或创建页表项
 */
pte_t* walk_create(pagetable_t pt, uint64 va)
{
    return walk(pt, va, 1);
}

/*
 * 映射单个页面
 * 
 * 参数：
 *   pt: 页表
 *   va: 虚拟地址（必须页对齐）
 *   pa: 物理地址（必须页对齐）
 *   perm: 权限位（PTE_R, PTE_W, PTE_X, PTE_U等）
 * 
 * 返回：0成功，-1失败
 */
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
    /* 注意：pa是物理地址，需要转换为PPN格式 */
    *pte = (((uint64)pa >> PGSHIFT) << PTE_PPN_SHIFT) | PTE_V | perm;
    
    return 0;
}

/*
 * 映射一个区域（多个页面）
 * 
 * 参数：
 *   pt: 页表
 *   va: 虚拟地址起始（会自动向上对齐）
 *   pa: 物理地址起始（会自动向上对齐）
 *   size: 区域大小
 *   perm: 权限位
 * 
 * 返回：0成功，-1失败
 */
int map_region(pagetable_t pt, uint64 va, uint64 pa, uint64 size, int perm)
{
    uint64 va_start, pa_start;
    uint64 pages;
    int ret;
    
    /* 地址对齐 */
    va_start = PGROUNDDOWN(va);
    pa_start = PGROUNDDOWN(pa);
    size = PGROUNDUP(size);
    pages = size / PGSIZE;
    
    /* 限制最大映射页数，避免卡住 */
    if (pages > 10000) {
        printf("map_region: too many pages (%d), limiting to 10000\n", (int)pages);
        pages = 10000;
    }
    
    /* 逐页映射 */
    for (uint64 i = 0; i < pages; i++) {
        ret = map_page(pt, va_start + i * PGSIZE, pa_start + i * PGSIZE, perm);
        if (ret < 0) {
            printf("map_region: failed at page %d\n", (int)i);
            return -1;
        }
        
        /* 每1000页输出一次进度（可选，用于调试） */
        if ((i + 1) % 1000 == 0) {
            printf("map_region: mapped %d/%d pages\n", (int)(i + 1), (int)pages);
        }
    }
    
    return 0;
}

/*
 * 创建新的页表
 * 
 * 分配一个页作为根页表，并清零
 */
pagetable_t create_pagetable(void)
{
    pagetable_t pt;
    
    pt = (pagetable_t)alloc_page();
    if (pt == 0) {
        return 0;
    }
    
    memzero(pt, PGSIZE);
    return pt;
}

/*
 * 销毁页表（递归释放所有页表页）
 * 
 * 注意：只释放页表页，不释放数据页
 */
static void destroy_pagetable_recursive(pagetable_t pt, int level)
{
    pte_t* pte;
    pagetable_t child_pt;
    
    if (pt == 0) {
        return;
    }
    
    if (level == 0) {
        /* 最后一级，直接释放 */
        free_page(pt);
        return;
    }
    
    /* 遍历当前级的所有页表项 */
    for (int i = 0; i < 512; i++) {
        pte = &pt[i];
        if (*pte & PTE_V) {
            /* 如果指向下一级页表（不是叶子节点），递归释放 */
            if (!(*pte & (PTE_R | PTE_W | PTE_X))) {
                child_pt = (pagetable_t)PTE_PPN(*pte);
                destroy_pagetable_recursive(child_pt, level - 1);
            }
        }
    }
    
    /* 释放当前页表页 */
    free_page(pt);
}

void destroy_pagetable(pagetable_t pt)
{
    if (pt == 0) {
        return;
    }
    destroy_pagetable_recursive(pt, 2);
}

/*
 * 打印页表内容（调试用）
 * 递归打印所有有效的映射
 */
static void dump_pagetable_recursive(pagetable_t pt, uint64 base_va, int level)
{
    pte_t* pte;
    uint64 va, pa;
    
    if (pt == 0) {
        return;
    }
    
    for (int i = 0; i < 512; i++) {
        pte = &pt[i];
        if (*pte & PTE_V) {
            va = base_va | ((uint64)i << VPN_SHIFT(level));
            
            if (level == 0) {
                /* 叶子节点：打印映射 */
                pa = PTE_PPN(*pte);
                printf("  va=0x%x -> pa=0x%x", (uint32)va, (uint32)pa);
                printf(" [%c%c%c%c]\n",
                    (*pte & PTE_R) ? 'R' : '-',
                    (*pte & PTE_W) ? 'W' : '-',
                    (*pte & PTE_X) ? 'X' : '-',
                    (*pte & PTE_U) ? 'U' : '-');
            } else {
                /* 中间节点：递归打印 */
                pagetable_t child_pt = (pagetable_t)PTE_PPN(*pte);
                dump_pagetable_recursive(child_pt, va, level - 1);
            }
        }
    }
}

void dump_pagetable(pagetable_t pt, int level)
{
    printf("=== Page Table Dump (Level %d) ===\n", level);
    dump_pagetable_recursive(pt, 0, level);
    printf("===================================\n");
}

