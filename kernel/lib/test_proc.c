#include "lib/print.h"
#include "lib/lock.h"
#include "proc/proc.h"
#include "proc/cpu.h"
#include "riscv.h"

extern proc_t procs[NPROC];

// 简单的时间获取（cycle 计数）
static inline uint64 rdtime(void)
{
    uint64 x;
    asm volatile("rdtime %0" : "=r"(x));
    return x;
}

static spinlock_t buf_lock;
static int buffer_count = 0;
static int produced = 0;
static int consumed = 0;

static void simple_task(void)
{
    printf("[simple_task] pid=%d running\n", myproc()->pid);
    yield();
    printf("[simple_task] pid=%d exiting\n", myproc()->pid);
    proc_exit(0);
}

static void cpu_intensive_task(void)
{
    uint64 sum = 0;
    for(int i = 0; i < 100000; i++) {
        sum += i;
    }
    (void)sum;
    printf("[cpu_intensive] pid=%d done\n", myproc()->pid);
    proc_exit(0);
}

static void producer_task(void)
{
    for(int i = 0; i < 5; i++) {
        spinlock_acquire(&buf_lock);
        buffer_count++;
        produced++;
        printf("[producer] produced, buffer=%d\n", buffer_count);
        spinlock_release(&buf_lock);
        yield();
    }
    proc_exit(0);
}

static void consumer_task(void)
{
    while(consumed < 5) {
        spinlock_acquire(&buf_lock);
        if(buffer_count > 0) {
            buffer_count--;
            consumed++;
            printf("[consumer] consumed, buffer=%d\n", buffer_count);
        }
        spinlock_release(&buf_lock);
        yield();
    }
    proc_exit(0);
}

void test_process_creation(void)
{
    printf("=== Process Creation Test ===\n");
    int pid = create_process(simple_task);
    if(pid <= 0) {
        printf("create_process failed\n");
        return;
    }
    printf("Created pid=%d\n", pid);

    int count = 0;
    for(int i = 0; i < NPROC + 5; i++) {
        int cpid = create_process(simple_task);
        if(cpid > 0) {
            count++;
        } else {
            break;
        }
    }
    printf("Created %d additional processes\n", count);

    for(int i = 0; i < count + 1; i++) {
        wait_process(NULL);
    }
}

void test_scheduler(void)
{
    printf("=== Scheduler Test ===\n");
    for(int i = 0; i < 3; i++) {
        create_process(cpu_intensive_task);
    }
    uint64 start = rdtime();
    int finished = 0;
    while(finished < 3) {
        if(wait_process(NULL) > 0) {
            finished++;
        }
    }
    uint64 end = rdtime();
    printf("Scheduler test finished, cycles=%lu\n", end - start);
}

void test_synchronization(void)
{
    printf("=== Synchronization Test ===\n");
    spinlock_init(&buf_lock, "buf");
    buffer_count = produced = consumed = 0;
    create_process(producer_task);
    create_process(consumer_task);
    int done = 0;
    while(done < 2) {
        if(wait_process(NULL) > 0) done++;
    }
    printf("Synchronization test completed\n");
}

void debug_proc_table(void)
{
    printf("=== Process Table ===\n");
    for(int i = 0; i < NPROC; i++) {
        proc_t *p = &procs[i];
        if(p->state != PROC_STATE_UNUSED) {
            printf("PID:%d State:%d Parent:%d\n", p->pid, p->state, p->parent ? p->parent->pid : -1);
        }
    }
}

void run_proc_tests(void)
{
    test_process_creation();
    test_scheduler();
    test_synchronization();
    printf("All tests done.\n");
    proc_exit(0);
}

