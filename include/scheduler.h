#pragma once
#include <stdint.h>
#include "config.h"
#include "interrupts.h"
#include "thread.h"

//define la bitmask per i thread ready
extern thread_bitmap_t ready_mask;

extern thread_bitmap_t maschere_priorita_ready[MAX_PRIORITA + 1];   //mask priorita th per sched

extern thread_t *thread_corrente;   //th running 

extern thread_t *pool_threads[MAX_THREADS_GLOBAL];  //th attivi

// Valore dei tiid liberi
extern thread_bitmap_t tid_liberi;

//      API     //
void accoda_thread(thread_t *t);
void richiedi_yield(void);


//      SCHED   //
void inizializza_scheduler(void);
void aggiungi_a_scheduler(thread_t *t);     //check compatibilita per th ready

void tick_scheduler(void);// Chiamata da ISR o da yield per eseguire il dispatch (.old)

void avvia_scheduler(thread_t *primo);      //init primo th (idle ?)

void aggiorna_priorita_scheduler(thread_t *t, uint8_t nuova_priorita);

thread_t *trova_prossimo_thread(void);

// funzioni di gestione energetica per deep sleep
void imposta_risparmio_energia(uint8_t abilitato);
uint8_t risparmio_energia_abilitato(void);

uint32_t ottieni_tick_sistema(void);
