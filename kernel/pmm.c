/* kernel/pmm.c
 * 物理内存管理器实现
 * 参考 xv6 的 kalloc.c
 * 
 * 设计要点：
 * 1. 使用空闲页链表管理可用内存
 * 2. 每个空闲页的前8字节存储指向下一个空闲页的指针
 * 3. 不需要额外的元数据，利用空闲页本身存储链表指针
 */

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

/* 空闲页链表头 */
struct run {
    struct run *next;
};

static struct run *freelist = 0;
static uint64 mem_start = 0;
static uint64 mem_end = 0;
static int total_pages = 0;
static int free_pages = 0;

/*
 * 初始化物理内存管理器
 * 
 * 内存布局：
 * - 内核代码和数据：KERNBASE 到 _end
 * - 可用内存：_end 到 PHYSTOP
 * 
 * 初始化过程：
 * 1. 确定可分配内存范围
 * 2. 将可用内存按页对齐
 * 3. 构建空闲页链表
 */
void pmm_init(void)
{
    extern char _end[];
    uint64 start, end;
    
    /* 确定可分配内存范围：从_end向上对齐到页边界，到PHYSTOP */
    start = PGROUNDUP((uint64)_end);
    end = PHYSTOP;
    
    mem_start = start;
    mem_end = end;
    
    printf("pmm_init: memory range [0x%x, 0x%x)\n", (uint32)start, (uint32)end);
    
    /* 将可用内存加入空闲链表 */
    char *p = (char*)start;
    while (p + PGSIZE <= (char*)end) {
        free_page(p);
        p += PGSIZE;
    }
    
    total_pages = (end - start) / PGSIZE;
    free_pages = total_pages;
    
    printf("pmm_init: %d pages available\n", free_pages);
}

/*
 * 分配一个物理页
 * 
 * 算法：从空闲链表头部取出一个页面
 * 时间复杂度：O(1)
 */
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

/*
 * 释放一个物理页
 * 
 * 算法：将页面加入空闲链表头部
 * 时间复杂度：O(1)
 * 
 * 防止double-free：可以添加检查，但简化实现中省略
 */
void free_page(void* page)
{
    struct run *r;
    
    if (((uint64)page % PGSIZE) != 0 || (uint64)page < mem_start || (uint64)page >= mem_end) {
        printf("free_page: invalid page address 0x%x\n", (uint32)(uint64)page);
        return;
    }
    
    r = (struct run*)page;
    r->next = freelist;
    freelist = r;
    free_pages++;
}

/*
 * 分配连续的n个页面
 * 
 * 简化实现：多次调用alloc_page
 * 注意：这不能保证连续性，更好的实现需要伙伴系统或slab分配器
 */
void* alloc_pages(int n)
{
    void* pages[64];  /* 最多支持64页 */
    int i;
    
    if (n <= 0 || n > 64) {
        return 0;
    }
    
    /* 尝试分配n个页面 */
    for (i = 0; i < n; i++) {
        pages[i] = alloc_page();
        if (pages[i] == 0) {
            /* 分配失败，释放已分配的页面 */
            while (i > 0) {
                free_page(pages[--i]);
            }
            return 0;
        }
    }
    
    /* 简化实现：返回第一个页面
     * 注意：实际使用时需要确保这些页面是连续的
     */
    return pages[0];
}

/*
 * 内存统计信息
 */
void pmm_stats(void)
{
    printf("=== Physical Memory Statistics ===\n");
    printf("Memory range: [0x%x, 0x%x)\n", (uint32)mem_start, (uint32)mem_end);
    printf("Total pages: %d\n", total_pages);
    printf("Free pages: %d\n", free_pages);
    printf("Used pages: %d\n", total_pages - free_pages);
    printf("===================================\n");
}

