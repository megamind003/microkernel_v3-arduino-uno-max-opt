#pragma once
#include "config.h"
#include <stddef.h>
#include <stdint.h>

#if SLAB_BUF_ABILITATO

#ifndef SLAB_BUF_POOL_COUNT
#define SLAB_BUF_POOL_COUNT 6     // Numero di buffer nel pool , staticamente perche non ci sta spazio su arduino uno 
#endif

#ifndef SLAB_BUF_SLOT_SIZE
#define SLAB_BUF_SLOT_SIZE 16     // dimensione in byte di ciascun buffer
#endif


void inizializza_slab(void);
void* alloca_slab(size_t size);
void libera_slab(void* ptr);
uint8_t conta_liberi_slab(void);


//debuh enable
void stampa_statistiche_slab(void);

#endif 