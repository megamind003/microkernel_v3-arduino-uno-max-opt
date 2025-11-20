#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "thread.h"
#include "config.h"

//#include "sem_v1"

#ifndef SEM_MAX_WAITING
#define SEM_MAX_WAITING 4     // numero massimo di thread in coda di attesa
#endif

typedef struct {
    volatile int8_t count;
    thread_t* attesa[SEM_MAX_WAITING];
    uint8_t testa, coda;
    uint8_t num_in_attesa;
} sem_t;

extern volatile bool richiesta_yield;       //flag .old sched //compatibilita

// array globale dei semafori
extern sem_t *lista_semafori[MAX_SEMAFORI];
extern uint8_t conta_semafori;


//  SEM     //
void inizializza_sem(sem_t *sem, int8_t valore);
int attendi_sem(sem_t *sem);
int try_sem_wait(sem_t *sem);
void signal_sem(sem_t *sem);
void signal_sem_da_isr(sem_t *sem);
int attendi_sem_tempo(sem_t *sem, uint16_t timeout_ticks);
void gestore_tick_sem(void);        // per sched

// funzione interna per svegliare un thread (extern?)
void sveglia_thread(thread_t *t);
