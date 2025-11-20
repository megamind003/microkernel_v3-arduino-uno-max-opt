#pragma once
#include <stdint.h>
#include <stdbool.h>

#include "thread.h"
//void context_switch_save(void);
//void context_switch_restore(void);
void context_switch(thread_t *prossimo);

void save_context(uint16_t *saved_sp);  // save th corrente nello stack pointer
void restore_context(uint16_t sp);

//*init idle stack th
void init_main_context(void);