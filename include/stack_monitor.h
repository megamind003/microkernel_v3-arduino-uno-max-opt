#pragma once
#include <stdint.h>
#include "config.h"
#include "thread.h"
#include "process.h"

void inizializza_stack_monitor(void);       //check +  padding 

void tick_monitor_stack(void);
void stampa_utilizzo_stack(void);
void print_stack_usage(void); 

#if SLAB_STACK_ABILITATO
void stampa_statistiche_slab_stack(void);
#endif

// TODO da fixare
uint8_t percentuale_utilizzo_stack(thread_t *t);        
uint16_t byte_liberi_stack(thread_t *t);
