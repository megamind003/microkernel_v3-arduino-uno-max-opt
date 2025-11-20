#pragma once
#include <stdint.h>
#include "thread.h"
#include "config.h"

typedef enum {
    PROC_PRONTO,
    PROC_IN_ESECUZIONE,   // (almeno un thread running)
    PROC_BLOCCATO,   // (TUTTI i thread bloccati)
    PROC_TERMINATO
} stato_processo_t;

typedef struct {        // definisco come processo uno spazio |"logico" che delimita i propri """thread"""
    thread_t *threads[MAX_THREADS_PER_PROC]; // trhead appartenenti al processo
    
    uint8_t pid;//pid proc
    uint8_t priorita;   //0 più alta
    stato_processo_t stato; // stato  processo
    uint8_t num_threads; // Numero di thread attualmente associati      var _ ?
} __attribute__((packed)) processo_t;

// array globale dei processi
extern processo_t *processi[MAX_PROCESSI];

// funzioni principali di gestione dei processi
int crea_processo(processo_t *p, uint8_t priorita);
int aggiungi_thread_a_processo(processo_t *p, thread_t *t);
void termina_processo(processo_t *p);

// funzioni di supporto
processo_t *ottieni_processo_da_pid(uint8_t pid);
uint8_t conta_processi_attivi(void);
