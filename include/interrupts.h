#pragma once
#include <avr/io.h>
#include <avr/interrupt.h>

void inizializza_interrupt(void);    

// Funzioni per gestione deep sleep
void prepara_per_deep_sleep(void);
void ripristina_deep_sleep(void);
uint8_t deep_sleep(void);


//wt
void disabilita_watchdog(void);
void configura_interrupt_watchdog(void);
