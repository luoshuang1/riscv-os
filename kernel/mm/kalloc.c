#include "mm/kalloc.h"
#include "memlayout.h"
#include "lib/lock.h"

/*
 * 物理页分配器（移植自 Lab3）
 * - 采用 run_t 空闲链表结构，一页即一个节点，无需额外元数据。
 * - freerange() 扫描 [end, PHYSTOP) 区域，自动跳过 KERNBASE 以下的内存，
 *   避免误伤固件与设备映射。
 * - 分配时自动清零页面，保证“零页”语义，方便后续做安全隔离或 COW。
 */

extern char _end[];

typedef struct run {
    struct run* next;
} run_t;

static struct {
    spinlock_t lk;
    run_t* freelist;
} kmem;

static inline void mm_bzero(void* p, uint64 n)
{
    unsigned char* s = (unsigned char*)p;
    while (n--) *s++ = 0;
}

static void freerange(void* vstart, void* vend)
{
    uint64 p = PGROUNDUP((uint64)vstart);
    for (; p + PGSIZE <= (uint64)vend; p += PGSIZE) {
        if (p < KERNBASE) continue;
        run_t* r = (run_t*)p;
        r->next = kmem.freelist;
        kmem.freelist = r;
    }
}

void kalloc_init(void)
{
    spinlock_init(&kmem.lk, "kalloc");
    kmem.freelist = 0;
    freerange(_end, (void*)PHYSTOP);
}

void* kalloc(void)
{
    spinlock_acquire(&kmem.lk);
    run_t* r = kmem.freelist;
    if (r) kmem.freelist = r->next;
    spinlock_release(&kmem.lk);

    if (r) mm_bzero(r, PGSIZE);
    return (void*)r;
}

void kfree(void* p)
{
    if (!p) return;
    if (((uint64)p % PGSIZE) != 0) return;
    if ((uint64)p < KERNBASE || (uint64)p >= PHYSTOP) return;

    run_t* r = (run_t*)p;
    spinlock_acquire(&kmem.lk);
    r->next = kmem.freelist;
    kmem.freelist = r;
    spinlock_release(&kmem.lk);
}

