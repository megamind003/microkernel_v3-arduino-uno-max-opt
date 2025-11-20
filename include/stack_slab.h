#pragma once
#include "config.h"
#include <stdint.h>
#include <stddef.h>


//.old  ==> fixed slab_alloc_stack

#if SLAB_BUF_ENABLED && !SLAB_STACK_ENABLED
#include "slab.h"
static inline uint8_t* slab_alloc_stack(void) {
    return (uint8_t*)slab_alloc(STACK_SIZE);
}

static inline void slab_free_stack(uint8_t* stack) {
    slab_free(stack);
}

extern void slab_print_stats(void);     // corrompe seriale printf/uart_p

#elif SLAB_STACK_ENABLED
void stack_slab_init(void);
uint8_t* slab_alloc_stack(void);
void slab_free_stack(uint8_t* stack);
void stack_slab_print_stats(void);
#endif

#if SLAB_BUF_ABILITATO && !SLAB_STACK_ABILITATO
#include "slab.h"

// livello di compatibilità per codice legacy che usa stack_slab.h
// ma reindirizza all'allocatore slab standard

static inline uint8_t* alloca_stack_slab(void) {
    return (uint8_t*)alloca_slab(DIM_STACK);
}

static inline void libera_stack_slab(uint8_t* stack) {
    libera_slab(stack);
}

extern void stampa_statistiche_slab(void);

#elif SLAB_STACK_ABILITATO
void stack_slab_init(void);  

uint8_t* alloca_stack_slab(void);

void libera_stack_slab(uint8_t* stack);

void stack_slab_print_stats(void);

#endif