#include "stack.h"

// ref slab 


#if !SLAB_ALLOCATOR_ABILITATO
uint8_t stacks[MAX_PROCESSI][MAX_THREADS_PER_PROC][DIM_STACK] __attribute__((aligned(2)));
#endif

// .old 

/*

#define MAX_PROCESSI 4
#define MAX_THREADS_PER_PROC 4
#define DIM_STACK 32

uint8_t stacks[MAX_PROCESSI][MAX_THREADS_PER_PROC][DIM_STACK];

void init_stack(uint8_t proc_id, uint8_t thread_id) {
    for (int i = 0; i < DIM_STACK; i++) {
        stacks[proc_id][thread_id][i] = 0;
    }
}

void push(uint8_t proc_id, uint8_t thread_id, uint8_t value) {
    static uint16_t pos[MAX_PROCESSI][MAX_THREADS_PER_PROC] = {0};
    if (pos[proc_id][thread_id] < DIM_STACK) {
        stacks[proc_id][thread_id][pos[proc_id][thread_id]++] = value;
    }
}

uint8_t pop(uint8_t proc_id, uint8_t thread_id) {
    static uint16_t pos[MAX_PROCESSI][MAX_THREADS_PER_PROC] = {0};
    if (pos[proc_id][thread_id] > 0) {
        return stacks[proc_id][thread_id][--pos[proc_id][thread_id]];
    }
    return 0;
}

void use_stack() {
    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        for (uint8_t j = 0; j < MAX_THREADS_PER_PROC; j++) {
            init_stack(i, j);
            for (int k = 0; k < DIM_STACK / 2; k++) {
                push(i, j, k);
            }
            for (int k = 0; k < DIM_STACK / 2; k++) {
                pop(i, j);
            }
        }
    }
}


*/