#ifndef TASK_H
#define TASK_H

#include <stdint.h>

typedef void (*task_fn_t)(void);

typedef enum {
    TASK_STATE_RUNNABLE = 0,
    TASK_STATE_RUNNING  = 1,
} task_state_t;

typedef struct task {
    uint64_t kstack_top; /* high address, 16-byte aligned; TSS.rsp0 while task may run user code */
    uint64_t rsp;        /* saved kernel RSP while not running */
    uint64_t cr3;        /* page table root (physical); kernel tasks use vmm_kernel_cr3() */
    struct task *next;
    int id;
    task_state_t state;
} task_t;

void task_init(void);
void task_arm_idle_rsp(void); /* mov RSP to idle kernel stack; call before sti if idle */
task_t *task_create(task_fn_t fn);
/* Per-process user AS + same blob/stack as init; runs kernel yield loop until exec */
task_t *task_create_user(void);
void schedule(void);

extern task_t *task_current;
extern task_t idle_task;

#endif
