#include "mm/vm.h"
#include "mm/kalloc.h"
#include "memlayout.h"
#include "riscv.h"
#include "string.h"

extern int printf(const char* fmt, ...);
extern void panic(const char* msg);

/*
 * Sv39 页表管理（简化版）
 * - walk()/map_pages()：提供基础映射与懒分配逻辑。
 * - kvminit()/kvminithart()：构建内核恒等映射并刷新 TLB。
 * - dump_pagetable()：递归打印页表，方便调试/实验展示。
 */

pagetable_t kernel_pagetable;
extern char etext[];

static inline void mm_assert(int cond, const char* msg)
{
    if (!cond) panic(msg);
}

static int dump_lines_left = 256;

pte_t* walk(pagetable_t pagetable, uint64 va, int alloc)
{
    if (va >= (1ULL << 39)) return 0;
    for (int level = 2; level > 0; level--) {
        pte_t* pte = &pagetable[PX(level, va)];
        if (*pte & PTE_V) {
            pagetable = (pagetable_t)PTE2PA(*pte);
        } else {
            if (!alloc) return 0;
            void* newpage = kalloc();
            if (newpage == 0) return 0;
            *pte = PA2PTE((uint64)newpage) | PTE_V;
            pagetable = (pagetable_t)newpage;
        }
    }
    return &pagetable[PX(0, va)];
}

int map_pages(pagetable_t pagetable, uint64 va, uint64 pa, uint64 size, int perm)
{
    mm_assert((perm & PTE_V) == 0, "perm must not contain PTE_V");
    mm_assert((pa & (PGSIZE-1)) == 0, "pa must be page-aligned");

    uint64 a = PGROUNDDOWN(va);
    uint64 last = PGROUNDDOWN(va + size - 1);
    for (;;) {
        pte_t* pte = walk(pagetable, a, 1);
        if (pte == 0) return -1;
        if (*pte & PTE_V) return -2;
        *pte = PA2PTE(pa) | perm | PTE_V | PTE_A | ((perm & PTE_W) ? PTE_D : 0);
        if (a == last) break;
        a += PGSIZE;
        pa += PGSIZE;
    }
    return 0;
}

// mappages 是 map_pages 的别名，用于兼容性
int mappages(pagetable_t pagetable, uint64 va, uint64 size, uint64 pa, int perm)
{
    return map_pages(pagetable, va, pa, size, perm);
}

static void kvmmap(uint64 va, uint64 pa, uint64 size, int perm)
{
    if (map_pages(kernel_pagetable, va, pa, size, perm) != 0)
        panic("kvmmap failed");
}

void kvminit(void)
{
    kernel_pagetable = (pagetable_t)kalloc();
    if (!kernel_pagetable) panic("kvminit: no mem for kernel_pagetable");
    for (int i = 0; i < 512; i++) kernel_pagetable[i] = 0;

    kvmmap(KERNBASE, KERNBASE, (uint64)etext - KERNBASE, PTE_R | PTE_X | PTE_A);
    kvmmap((uint64)etext, (uint64)etext, PHYSTOP - (uint64)etext, PTE_R | PTE_W | PTE_A | PTE_D);
    kvmmap(UART0, UART0, UART0_SIZE, PTE_R | PTE_W | PTE_A);
}

void kvminithart(void)
{
    uint64 satp = SATP_SV39 | (((uint64)kernel_pagetable) >> 12);
    w_satp(satp);
    sfence_vma_all();
}

static void dump_pt(pagetable_t pt, int level, uint64 va_base)
{
    if (level < 0 || dump_lines_left <= 0) return;
    for (int i = 0; i < 512 && dump_lines_left > 0; i++) {
        pte_t pte = pt[i];
        if (!(pte & PTE_V)) continue;
        uint64 next_va = va_base | ((uint64)i << (PGSHIFT + 9*level));
        int isleaf = (pte & (PTE_R|PTE_W|PTE_X)) != 0;
        uint64 pa = PTE2PA(pte);
        printf("L%d[%d] VA=0x%lx PA=0x%lx %s flags:%c%c%c%c%c%c%c%c\n",
               level, i, next_va, pa, isleaf ? "LEAF" : "NODE",
               (pte&PTE_V)?'V':'-', (pte&PTE_R)?'R':'-', (pte&PTE_W)?'W':'-',
               (pte&PTE_X)?'X':'-', (pte&PTE_U)?'U':'-', (pte&PTE_G)?'G':'-',
               (pte&PTE_A)?'A':'-', (pte&PTE_D)?'D':'-');
        dump_lines_left--;
        if (!isleaf && level > 0) {
            dump_pt((pagetable_t)pa, level - 1, next_va);
        }
    }
}

void dump_pagetable(pagetable_t pt)
{
    dump_lines_left = 256;
    printf("=== dump pagetable @ %p (satp=0x%lx) ===\n", pt, r_satp());
    dump_pt(pt, 2, 0);
    printf("=== end dump ===\n");
}

// 检查PTE是否为用户可访问的有效页面
static inline int
is_user_accessible_page(pte_t pte)
{
    return (pte & PTE_V) && (pte & PTE_U);
}

// 查找虚拟地址，返回物理地址，
// 如果没有映射则返回0
// 只能用于查找用户页面
uint64
walkaddr(pagetable_t pagetable, uint64 va)
{
    pte_t *pte;
    uint64 pa;

    if (va >= MAXVA)
        return 0;

    pte = walk(pagetable, va, 0);
    if (pte == 0)
        return 0;

    if (!is_user_accessible_page(*pte)){
        return 0;
    }

    pa = PTE2PA(*pte);
    return pa;
}

// 计算在当前页面中可以复制的字节数
static inline uint64
bytes_to_copy_in_page(uint64 va, uint64 remaining_len)
{
    uint64 page_offset = va - PGROUNDDOWN(va);
    uint64 bytes_in_page = PGSIZE - page_offset;
    return (bytes_in_page > remaining_len) ? remaining_len : bytes_in_page;
}

// 从内核复制到用户
// 将len字节从src复制到给定页表中的虚拟地址dstva
// 成功返回0，错误返回-1
int copyout(pagetable_t pagetable, uint64 dstva, char *src, uint64 len)
{
    uint64 bytes_to_copy, page_va, page_pa;

    while (len > 0)
    {
        page_va = PGROUNDDOWN(dstva);
        page_pa = walkaddr(pagetable, page_va);
        if (page_pa == 0)
            return -1; // 页面映射不存在或不可访问

        bytes_to_copy = bytes_to_copy_in_page(dstva, len);

        uint64 dest_offset = dstva - page_va;
        memmove((void *)(page_pa + dest_offset), src, bytes_to_copy);

        len -= bytes_to_copy;
        src += bytes_to_copy;
        dstva = page_va + PGSIZE; // 移到下一页
    }
    return 0;
}

// 从用户复制到内核
// 将len字节从给定页表中的虚拟地址srcva复制到dst
// 成功返回0，错误返回-1
int copyin(pagetable_t pagetable, char *dst, uint64 srcva, uint64 len)
{
    uint64 bytes_to_copy, page_va, page_pa;

    while (len > 0)
    {
        page_va = PGROUNDDOWN(srcva);
        page_pa = walkaddr(pagetable, page_va);
        if (page_pa == 0)
            return -1; // 页面映射不存在或不可访问

        bytes_to_copy = bytes_to_copy_in_page(srcva, len);

        uint64 src_offset = srcva - page_va;
        memmove(dst, (void *)(page_pa + src_offset), bytes_to_copy);

        len -= bytes_to_copy;
        dst += bytes_to_copy;
        srcva = page_va + PGSIZE; // 移到下一页
    }
    return 0;
}

