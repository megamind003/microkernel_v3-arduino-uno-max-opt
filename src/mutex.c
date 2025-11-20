#include "mutex.h"
#include "scheduler.h"
#include "interrupts.h"

#include "thread.h"

//per warning compilazione
#include <stddef.h>     


void inizializza_mutex(mutex_t *m) {
    inizializza_sem(&m->sem, 1);
    m->proprietario = NULL;
}

void blocca_mutex(mutex_t *m) {
    cli();
    if (m->proprietario == thread_corrente) {
        sei();
        return;
    }
    // ereditarieta delle priorità,da rivedere
    if (m->proprietario) {
        m->prio_proprietario = get_th_priority(m->proprietario);
        set_th_priority(m->proprietario, get_th_priority(thread_corrente));
    }
    sei();
    attendi_sem(&m->sem);
    m->proprietario = thread_corrente;
    m->prio_proprietario = get_th_priority(thread_corrente);
}

int try_mutex_lock(mutex_t *m) {
    if (try_sem_wait(&m->sem) == 0) {
        m->proprietario = thread_corrente;
        m->prio_proprietario = get_th_priority(thread_corrente);
        return 0;
    }
    return -1;
}

void sblocca_mutex(mutex_t *m) {
    cli();
    set_th_priority(thread_corrente, m->prio_proprietario);
    m->proprietario = NULL;
    sei();
    signal_sem(&m->sem);
}
