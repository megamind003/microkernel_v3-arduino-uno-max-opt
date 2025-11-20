#pragma once
#include "config.h"
#include <stdint.h>

#if PROFILING_ABILITATO

// init buffer seriale
void inizializza_profiling(void);
void registra_tick_profiling(uint8_t tid);      //reg th ogni tick fissato
void registra_cs_out_profiling(uint8_t tid); //stampa context switch e check bound ( thread switchato)
void registra_cs_in_profiling(uint8_t tid);

uint8_t report_profiling_se_scaduto(void);      //flush seriale report

void genera_report_profiling(void);

#endif