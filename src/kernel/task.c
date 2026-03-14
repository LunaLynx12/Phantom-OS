#include "kernel/task.h"
#include "kernel/kmalloc.h"
#include "kernel/tss.h"
#include "kernel/vmm.h"
#include "kernel/syscall.h"
#include "kernel/printk.h"
#include <stddef.h>
#include <stdint.h>

extern void context_switch(uint64_t *old_rsp, uint64_t new_rsp, uint64_t new_cr3);

#define TASK_KSTACK 8192u

task_t idle_task;
static int next_id = 1;

task_t *task_current;

static uint64_t *alloc_kstack_top(void)
{
    uint8_t *mem;
    uint64_t *top;
    mem = (uint8_t *)kmalloc(TASK_KSTACK);
    if (!mem)
        return NULL;
    top = (uint64_t *)(mem + TASK_KSTACK);
    return (uint64_t *)((uintptr_t)top & ~15ull);
}

void task_init(void)
{
    uint64_t *top = alloc_kstack_top();
    uintptr_t kcr3;
    if (!top)
        return;
    __asm__ volatile("mov %%cr3, %0" : "=r"(kcr3));
    idle_task.kstack_top = (uint64_t)(uintptr_t)top;
    idle_task.rsp = 0;
    idle_task.cr3 = (uint64_t)(kcr3 & ~0xFFFull);
    idle_task.next = &idle_task;
    idle_task.id = 0;
    idle_task.state = TASK_STATE_RUNNABLE;
    task_current = &idle_task;
    tss_set_rsp0(idle_task.kstack_top);
}

void task_arm_idle_rsp(void)
{
    if (idle_task.kstack_top)
        __asm__ volatile("mov %%rsp, %0" : : "r"(idle_task.kstack_top) : "memory");
}

static void insert_before_idle(task_t *t)
{
    task_t *p = &idle_task;
    while (p->next != &idle_task)
        p = p->next;
    p->next = t;
    t->next = &idle_task;
}

task_t *task_create(task_fn_t fn)
{
    task_t *t;
    uint64_t *top;
    uint64_t *sp;
    unsigned i;

    if (!fn || !idle_task.kstack_top)
        return NULL;
    t = (task_t *)kmalloc(sizeof(task_t));
    if (!t)
        return NULL;
    top = alloc_kstack_top();
    if (!top) {
        return NULL;
    }

    t->kstack_top = (uint64_t)(uintptr_t)top;
    sp = top;
    *--sp = (uint64_t)(uintptr_t)fn;
    for (i = 0; i < 6u; i++)
        *--sp = 0;

    t->rsp = (uint64_t)(uintptr_t)sp;
    t->cr3 = vmm_kernel_cr3();
    t->id = next_id++;
    t->state = TASK_STATE_RUNNABLE;
    insert_before_idle(t);
    return t;
}

void schedule(void)
{
    task_t *prev, *next;

    if (!task_current || !idle_task.kstack_top)
        return;
    next = task_current->next;
    if (next == task_current)
        return;
    prev = task_current;
    task_current = next;
    prev->state = TASK_STATE_RUNNABLE;
    next->state = TASK_STATE_RUNNING;
    tss_set_rsp0(next->kstack_top);
    context_switch(&prev->rsp, next->rsp, next->cr3);
}

static void user_task_kernel_loop(void)
{
    for (;;)
        schedule();
}

task_t *task_create_user(void)
{
    task_t *t;
    uint64_t *top;
    uint64_t *sp;
    unsigned i;
    uint64_t pml4;

    if (!idle_task.kstack_top)
        return NULL;
    pml4 = vmm_create_user_address_space();
    if (!pml4) {
        printk("task_create_user: no PML4\n");
        return NULL;
    }
    /* install_user_as in syscall.c - link same TU? It's static - need non-static */
    if (syscall_install_user_as(pml4) != 0) {
        printk("task_create_user: install failed\n");
        return NULL;
    }

    t = (task_t *)kmalloc(sizeof(task_t));
    if (!t)
        return NULL;
    top = alloc_kstack_top();
    if (!top) {
        return NULL;
    }
    t->cr3 = pml4;
    sp = top;
    *--sp = (uint64_t)(uintptr_t)user_task_kernel_loop;
    for (i = 0; i < 6u; i++)
        *--sp = 0;
    t->kstack_top = (uint64_t)(uintptr_t)top;
    t->rsp = (uint64_t)(uintptr_t)sp;
    t->id = next_id++;
    t->state = TASK_STATE_RUNNABLE;
    insert_before_idle(t);
    return t;
}
