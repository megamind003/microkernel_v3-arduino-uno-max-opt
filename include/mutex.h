#pragma once
#include <stdint.h>
#include "semaphore.h"
#include "thread.h"
#include "config.h"


// Mutex con priority inheritance       //ref .old
typedef struct {
    sem_t sem;
    thread_t *proprietario;     // thread che ha preso il mutex
    uint8_t prio_proprietario; // priorità originale
    
} mutex_t;

//indovina cosa fanno :)
void inizializza_mutex(mutex_t *m);
void blocca_mutex(mutex_t *m);
int  try_mutex_lock(mutex_t *m);
void sblocca_mutex(mutex_t *m);
