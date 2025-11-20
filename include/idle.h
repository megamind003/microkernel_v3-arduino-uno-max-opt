#pragma once
#include <stdint.h>
#include "semaphore.h"
#include "thread.h"
#include "config.h"

extern thread_bitmap_t ready_mask;
extern uint8_t conta_semafori;
extern sem_t *lista_semafori[];

void inizializza_idle(void);

void esegui_idle(void);     //e' una sleep , ma piu leggera, per evitare che il sistema consumi energia (watt)
uint8_t check_idle(void);
void imposta_modalita_sleep_personalizzata(uint8_t mode);





uint8_t deep_sleep(void); 