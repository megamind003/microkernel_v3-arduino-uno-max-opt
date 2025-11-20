#include "semaphore.h"
#include "thread.h"
#include "scheduler.h"
#include "uart.h"
#include "config.h"
#include "idle.h"
#include "board.h"
#include "context_switch.h"


#include <avr/interrupt.h>          //todo da riscivere
#include <avr/sleep.h>
#include <errno.h>





extern thread_t *thread_corrente;
volatile bool richiesta_yield = false;      //per compatibilita con vecchio sched non preemptive

sem_t *lista_semafori[MAX_SEMAFORI];
uint8_t conta_semafori = 0;

void sveglia_thread(thread_t *t){
    if (!t) return;

    set_th_state(t, TH_PRONTO);
    t->timeout = 1;    
    accoda_thread(t);
    
    #if SEM_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SEM] Sveglia T"));
    send_char('0' + t->tid);
    send_string_P(P(" (prio "));
    send_char('0' + get_th_priority(t));
    send_string_P(P(")"));
    #else
    send_printf("\r\n[SEM] Sveglia T%d (prio %d)", t->tid, get_th_priority(t));
    #endif
    #endif
}

void inizializza_sem(sem_t *sem, int8_t valore) {
    if (!sem) return;
    
    sem->count = valore;
    sem->testa = 0;
    sem->coda = 0;
    sem->num_in_attesa = 0;
    
    if (conta_semafori < MAX_SEMAFORI) {
        lista_semafori[conta_semafori++] = sem;
    }
    
    #if SEM_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SEM] Init: "));
    send_char('0' + valore);
    #else
    send_printf("\r\n[SEM] Init: %d", valore);
    #endif
    #endif
}

int attendi_sem(sem_t *sem) {           //analogo della sem wait :)
    if (!sem) return -1;
    
    cli();
    
    if (sem->count > 0) {
        sem->count--;
        #if SEM_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[SEM] T"));
        send_char('0' + thread_corrente->tid);
        send_string_P(P(" ottenuto sem "));
        send_char('0' + sem->count);
        #else
        send_printf("\r\n[SEM] T%d ottenuto sem %d", thread_corrente->tid, sem->count);
        #endif
        #endif
        sei();
        return 0;
    }
    
    if (sem->num_in_attesa >= SEM_MAX_WAITING) {
        #if SEM_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[SEM] Coda piena!"));
        #else
        send_printf("\r\n[SEM] Coda piena!");
        #endif
        #endif
        sei();
        return -1;
    }
    #if SEM_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SEM] T"));
    send_char('0' + thread_corrente->tid);
    send_string_P(P(" in attesa"));
    #else
    send_printf("\r\n[SEM] T%d in attesa", thread_corrente->tid);
    #endif
    #endif
    
    sem->attesa[sem->coda] = thread_corrente;
    sem->coda = (sem->coda + 1) % SEM_MAX_WAITING;
    sem->num_in_attesa++;
    
    set_th_state(thread_corrente, TH_BLOCCATO);     //aggiungo alla coda e fermo il th
    
    sei();
    tick_scheduler();           //passo la palla al prossimo th che stava in attesa con priorita
    
    return 0;
}

int try_sem_wait(sem_t *sem) {
    if (!sem) return -1;
    
    cli();
    
    if (sem->count > 0) {           //se il sem ha spaizo
        sem->count--;
        sei();
        return 0;
    }
    
    sei();
    return -1;      // todo enum 
}

int attendi_sem_tempo(sem_t *sem, uint16_t timeout_ticks) {
    if (!sem) return -1;
    
    cli();
    
    if (sem->count > 0) {
        sem->count--;
        #if SEM_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[SEM] T"));
        send_char('0' + thread_corrente->tid);
        send_string_P(P(" ottenuto sem "));
        send_char('0' + sem->count);
        #else
        send_printf("\r\n[SEM] T%d ottenuto sem %d", thread_corrente->tid, sem->count);
        #endif
        #endif
        sei();
        return 0;
    }
    
    if (sem->num_in_attesa >= SEM_MAX_WAITING) {
        #if SEM_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[SEM] Coda piena!"));
        #else
        send_printf("\r\n[SEM] Coda piena!");
        #endif
        #endif
        sei();
        return -1;
    }
    
    #if SEM_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SEM] T"));
    send_char('0' + thread_corrente->tid);
    send_string_P(P(" in attesa ("));
    char buf[5];
    uint8_t i = 0;
    uint16_t n = timeout_ticks;
    do {
        buf[i++] = '0' + (n % 10);
        n /= 10;
    }while (n > 0);         //


    while (i > 0) {
        send_char(buf[--i]);
    }
    send_string_P(P(" tick)"));
    #else
    send_printf("\r\n[SEM] T%d in attesa (%d tick)", thread_corrente->tid, timeout_ticks);
    #endif
    #endif
    
    thread_corrente->timeout = timeout_ticks;
    sem->attesa[sem->coda] = thread_corrente;
    sem->coda = (sem->coda + 1) % SEM_MAX_WAITING;
    sem->num_in_attesa++;
    
    set_th_state(thread_corrente, TH_BLOCCATO);
    
    sei();
    tick_scheduler();
    
    if (thread_corrente->timeout == 0){             //thread in starvation
        return -1;
    }
    return 0;
}

void signal_sem(sem_t *sem){        //per qundo th non esce da th + livello di compatibilita per kernel 2.1           
    if (!sem) return;
    cli();
    if (sem->num_in_attesa > 0) {
        thread_t *thread_prio_max = NULL;
        uint8_t indice_prio_max = 0;
        uint8_t prio_max = MAX_PRIORITA + 1;
        
        //scorro maschera per avere lista th 
        for (uint8_t i = 0; i < sem->num_in_attesa; i++) {
            uint8_t idx = (sem->testa + i) % SEM_MAX_WAITING;
            thread_t *t = sem->attesa[idx];
            if (t && get_th_priority(t) < prio_max) {
                prio_max = get_th_priority(t);
                thread_prio_max = t;
                indice_prio_max = idx;
            }
        }
        
        if (thread_prio_max) {
            sem->attesa[indice_prio_max] = NULL;
            if (indice_prio_max == sem->testa){     // riordino la pila
                sem->testa = (sem->testa + 1) % SEM_MAX_WAITING;
            } else {    
                uint8_t next = (indice_prio_max + 1) % SEM_MAX_WAITING;     //qui la tratto come una linked
                while (next != sem->coda) {
                    sem->attesa[indice_prio_max] = sem->attesa[next];
                    indice_prio_max = next;
                    next = (next + 1) % SEM_MAX_WAITING;
                }
                //aggiorno la coda
                sem->coda = (sem->coda - 1 + SEM_MAX_WAITING) % SEM_MAX_WAITING;
            }
            


            sem->num_in_attesa--;
            
            #if SEM_DEBUG
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[SEM] Sveglia T"));
            send_char('0' + thread_prio_max->tid);
            #else
            send_printf("\r\n[SEM] Sveglia T%d", thread_prio_max->tid);
            #endif
            #endif
            
            sveglia_thread(thread_prio_max);
            
            // se priorità th più alta del th attuale faccio context switch
            if (get_th_priority(thread_prio_max) < get_th_priority(thread_corrente)) {
                #if SEM_DEBUG
                #if USA_STRINGHE_PROGMEM
                send_string_P(P(" (preempt)"));
                #endif
                #endif

                richiesta_yield = true;         //layer comaptibilita
            }
            
            sei();
            return;
        }
    }
    
    //se non ho th in attesa
    sem->count++;
    
    #if SEM_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SEM] Incrementato "));
    send_char('0' + sem->count);
    #else
    send_printf("\r\n[SEM] Incrementato %d", sem->count);
    #endif
    #endif
    
    sei();
}

void signal_sem_da_isr(sem_t *sem){     //se chiamato da interrupt
    if (!sem) return;
    if (sem->num_in_attesa > 0) {
        thread_t *thread_prio_max = NULL;
        uint8_t indice_prio_max = 0;
        uint8_t prio_max = MAX_PRIORITA + 1;


        for (uint8_t i = 0; i < sem->num_in_attesa; i++) {
            uint8_t idx = (sem->testa + i) % SEM_MAX_WAITING;
            thread_t *t = sem->attesa[idx];    
            if (t && get_th_priority(t) < prio_max) {
                prio_max = get_th_priority(t);
                thread_prio_max = t;
                indice_prio_max = idx;
            }
        }
        if (thread_prio_max) {
            sem->attesa[indice_prio_max] = NULL;
            if (indice_prio_max == sem->testa) {
                sem->testa = (sem->testa + 1) % SEM_MAX_WAITING;
            } else {
                uint8_t next = (indice_prio_max + 1) % SEM_MAX_WAITING;
                while (next != sem->coda) {
                    sem->attesa[indice_prio_max] = sem->attesa[next];
                    indice_prio_max = next;
                    next = (next + 1) % SEM_MAX_WAITING;
                }
                sem->coda = (sem->coda - 1 + SEM_MAX_WAITING) % SEM_MAX_WAITING;
            }
            sem->num_in_attesa--;            
            sveglia_thread(thread_prio_max);
            if (get_th_priority(thread_prio_max) < get_th_priority(thread_corrente)) {
                richiesta_yield = true;
            }
            
            return;
        }
    }
    sem->count++;
}



// .old

void gestore_tick_sem(void) {
    for (uint8_t s = 0; s < conta_semafori; s++) {
        sem_t *sem = lista_semafori[s];
        if (!sem) continue;
        bool modifica = false;
        
        for (uint8_t i = 0; i < sem->num_in_attesa; i++) {
            uint8_t idx = (sem->testa + i) % SEM_MAX_WAITING;
            thread_t *t = sem->attesa[idx];
            
            if (t && t->timeout > 0) {
                t->timeout--;
                if (t->timeout == 0) {
                    t->timeout = 0;
                    sem->attesa[idx] = NULL;
                    modifica = true;
                    
                    #if SEM_DEBUG
                    #if USA_STRINGHE_PROGMEM
                    send_string_P(P("\r\n[SEM] Timeout T"));
                    send_char('0' + t->tid);
                    #else
                    send_printf("\r\n[SEM] Timeout T%d", t->tid);
                    #endif
                    #endif
                    
                    sveglia_thread(t);
                }
            }
        }
        
        
        if (modifica){  //semaforo non uniforme
            uint8_t new_count = 0;
            thread_t *temp[SEM_MAX_WAITING];
            
            //copia i th non nulli in un array temporaneo       
            for (uint8_t i = 0; i < sem->num_in_attesa; i++) {
                uint8_t idx = (sem->testa + i) % SEM_MAX_WAITING;
                if (sem->attesa[idx] != NULL) {
                    temp[new_count++] = sem->attesa[idx];
                }
            }
            
            sem->num_in_attesa = new_count;
            sem->testa = 0;
            sem->coda = new_count;
            
            for (uint8_t i = 0; i < new_count; i++) {           //copio indietro
                sem->attesa[i] = temp[i];
            }
        }
    }
}
