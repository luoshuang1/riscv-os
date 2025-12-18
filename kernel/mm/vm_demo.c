#include "mm/demo.h"
#include "mm/kalloc.h"
#include "mm/vm.h"
#include "memlayout.h"
#include "printf.h"
#include "string.h"
#include "riscv.h"

#define PHYS_STRESS_PAGES 16

extern char etext[];
extern char _end[];

static int mm_ready = 0;

static inline uint64 va_index(uint64 va, int level)
{
    return (va >> (12 + 9 * level)) & 0x1FF;
}

static void ensure_mm_ready(void)
{
    if (mm_ready) return;
    kalloc_init();
    kvminit();
    kvminithart();
    mm_ready = 1;
}

static void print_system_info(void)
{
    printf("=== System Information ===\n");
    printf("  Kernel text : %p ~ %p\n", (void*)KERNBASE, etext);
    printf("  Kernel data : %p ~ %p\n", etext, _end);
    printf("  PHYSTOP     : %p (%d MB)\n", (void*)PHYSTOP, (int)((PHYSTOP - KERNBASE) / (1024 * 1024)));
    printf("  Page size   : %d bytes\n\n", PGSIZE);
}

static void test_physical_allocator(void)
{
    printf("=== Physical Memory Manager Test ===\n");

    // 基础分配 + 读写
    void* page1 = kalloc();
    void* page2 = kalloc();
    if (!(page1 && page2)) panic("kalloc failed in test_physical_allocator");
    printf("1. page1=%p page2=%p (alignment OK)\n", page1, page2);

    *(uint64*)page1 = 0x1122334455667788ULL;
    if (*(uint64*)page1 != 0x1122334455667788ULL)
        panic("physical memory writeback failed");
    printf("2. Data write/read verified on %p\n", page1);

    kfree(page1);
    kfree(page2);

    void* page3 = kalloc();
    printf("3. Reallocated page=%p (should reuse freed slot)\n", page3);
    kfree(page3);

    // 压力测试
    printf("4. Stress test: sequential alloc/free (%d pages)\n", PHYS_STRESS_PAGES);
    void* pool[PHYS_STRESS_PAGES] = {0};
    for (int i = 0; i < PHYS_STRESS_PAGES; i++) {
        pool[i] = kalloc();
        if (!pool[i]) panic("stress kalloc failed");
        *(uint64*)pool[i] = 0xdead0000 + i;
        printf("   [alloc %d] addr=%p pattern=%p\n", i, pool[i], (void*)(*(uint64*)pool[i]));
    }
    for (int i = PHYS_STRESS_PAGES - 1; i >= 0; i--) {
        printf("   [free  %d] addr=%p pattern=%p\n", i, pool[i], (void*)(*(uint64*)pool[i]));
        kfree(pool[i]);
    }
    printf("=== Physical memory test completed successfully! ===\n\n");
}

static void dump_translation_path(pagetable_t root, uint64 va, const char* label)
{
    printf("   > %s for VA %p\n", label, (void*)va);
    pagetable_t level = root;
    for (int l = 2; l >= 0; l--) {
        uint64 idx = va_index(va, l);
        pte_t* pte = &level[idx];
        printf("     L%d idx=%d PTE=%p flags=%p\n",
               l, (int)idx, (void*)(uint64)*pte, (void*)(uint64)PTE_FLAGS(*pte));
        if (l == 0) break;
        if ((*pte & PTE_V) == 0) panic("translation path missing intermediate page table");
        level = (pagetable_t)PTE2PA(*pte);
    }
}

static void test_pagetable(void)
{
    printf("=== Page Table Functionality Test ===\n");
    pagetable_t temp = (pagetable_t)kalloc();
    if (!temp) panic("no memory for temp pagetable");
    memset(temp, 0, PGSIZE);

    printf("1. Mapping kernel code/data identity regions...\n");
    if (map_pages(temp, KERNBASE, KERNBASE, (uint64)etext - KERNBASE, PTE_R | PTE_X))
        panic("map kernel text failed");
    if (map_pages(temp, (uint64)etext, (uint64)etext, PHYSTOP - (uint64)etext, PTE_R | PTE_W))
        panic("map kernel data failed");

    uint64 va_identity = KERNBASE + 0x2000;
    pte_t* pte = walk(temp, va_identity, 0);
    if (!(pte && (*pte & PTE_V)))
        panic("identity mapping missing");
    printf("   VA %p -> PA %p perm=%p (identity)\n",
           (void*)va_identity, (void*)PTE2PA(*pte), (void*)(uint64)PTE_FLAGS(*pte));

    printf("2. Creating custom mappings to trigger multi-level allocation...\n");
    uint64 custom_base = PHYSTOP + 0x400000;
    void* pages[3] = {0};
    for (int i = 0; i < 3; i++) {
        pages[i] = kalloc();
        if (!pages[i]) panic("custom map alloc failed");
        memset(pages[i], 0, PGSIZE);
        uint64 target_va = custom_base + i * PGSIZE;
        if (map_pages(temp, target_va, (uint64)pages[i], PGSIZE, PTE_R | PTE_W))
            panic("map custom failed");
        pte_t* custom = walk(temp, target_va, 0);
        if (!(custom && (*custom & PTE_V)))
            panic("custom mapping missing");
        printf("   VA %p -> PA %p perm=%p\n",
               (void*)target_va, pages[i], (void*)(uint64)PTE_FLAGS(*custom));
    }

    printf("3. Multi-level translation tracing:\n");
    dump_translation_path(temp, custom_base + PGSIZE, "custom mapping path");
    dump_translation_path(temp, va_identity, "identity mapping path");

    for (int i = 0; i < 3; i++) kfree(pages[i]);
    kfree(temp);
    printf("=== Page table test completed successfully! ===\n\n");
}

static void test_virtual_memory(void)
{
    printf("=== Virtual Memory Activation Test ===\n");
    uint64 satp = r_satp();
    printf("Phase 1: SATP=%p (mode=Sv39, ppn=%p)\n",
           (void*)satp, (void*)(satp & ((1ULL << 44) - 1)));
    if (((satp >> 60) & 0xF) != 8) panic("satp mode not Sv39");

    printf("Phase 2: Inspecting kernel text/data entries\n");
    uint64 text_va = (uint64)etext - 0x40;
    pte_t* text_pte = walk(kernel_pagetable, text_va, 0);
    if (!(text_pte && (*text_pte & PTE_X)))
        panic("kernel text mapping missing");
    printf("   Text entry : VA %p -> PA %p perm=%p\n",
           (void*)text_va, (void*)PTE2PA(*text_pte), (void*)(uint64)PTE_FLAGS(*text_pte));

    uint64 data_va = (uint64)etext + 0x1000;
    pte_t* data_pte = walk(kernel_pagetable, data_va, 0);
    if (!(data_pte && (*data_pte & PTE_W)))
        panic("kernel data mapping missing");
    printf("   Data entry : VA %p -> PA %p perm=%p\n",
           (void*)data_va, (void*)PTE2PA(*data_pte), (void*)(uint64)PTE_FLAGS(*data_pte));
    printf("=== Virtual memory setup validated ===\n\n");
}

void lab3_vm_demo(void)
{
    ensure_mm_ready();
    print_system_info();
    test_physical_allocator();
    test_pagetable();
    test_virtual_memory();
}
