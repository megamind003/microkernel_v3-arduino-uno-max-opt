#pragma once
#include <stdint.h>
#include "config.h"

#if !SLAB_ALLOCATOR_ABILITATO       // malloc static,meno overhead , ma meno dinamico
extern uint8_t stacks[MAX_PROCESSI][MAX_THREADS_PER_PROC][DIM_STACK];
#endif
