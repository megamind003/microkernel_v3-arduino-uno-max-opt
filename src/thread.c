#include "thread.h"
#include "stack.h"
#include "config.h"
#include "scheduler.h"
#include <avr/pgmspace.h>
#include <stdlib.h>
#include <time.h>
#include "uart.h"
#include "syscall.h"


#if SLAB_BUF_ABILITATO
#include "slab.h"
#endif
#if SLAB_STACK_ABILITATO
#include "stack_slab.h"
#endif

#include <stdio.h>
#include <string.h>
#include <avr/interrupt.h>

thread_bitmap_t tid_liberi = THREAD_BITMAP_ALL;//da rivedere
thread_t *pool_threads[MAX_THREADS_GLOBAL];
extern thread_t *thread_corrente;

static uint8_t contatore_tid_allocati = 0;


static uint16_t seme_casuale = 0x1234;          //non e' rilevante

//uso alg lsfr (sfrutto stato reg da iterazione precednte)
static uint8_t byte_casuale(void) {
    uint8_t lsb = seme_casuale & 1;
    seme_casuale >>= 1;
    if (lsb) {
        seme_casuale ^= 0xB400;
    }
    return (uint8_t)(seme_casuale & 0xFF);
}





static void verifica_dim_bitmap_thread(void) {
    #if DEBUG_THREAD
    if (MAX_THREADS_GLOBAL > (sizeof(thread_bitmap_t) * 8)) {       // <- check thread_bitmap
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[THR] CRITICO: thread_bitmap_t troppo piccola per MAX_THREADS_GLOBAL"));
        send_string_P(P("\r\n  Necessario "));
        char buf[4];
        itoa((MAX_THREADS_GLOBAL + 7) / 8, buf, 10);
        send_string(buf);
        send_string_P(P(" bytes, disponibili "));
        itoa(sizeof(thread_bitmap_t), buf, 10);
        send_string(buf);
        send_string_P(P(" bytes"));
        #else
        send_printf("\r\n[THR] CRITICO: thread_bitmap_t troppo piccola per MAX_THREADS_GLOBAL");
        send_printf("\r\n  Necessario %d bytes, disponibili %d bytes", (MAX_THREADS_GLOBAL + 7) / 8, sizeof(thread_bitmap_t));
        #endif
    }
    #endif
}

void inizializza_subsistema_thread(void) {
    for (uint8_t i = 0; i < MAX_THREADS_GLOBAL; i++) {
        pool_threads[i] = NULL;
    }
    
    tid_liberi = THREAD_BITMAP_ALL;
    contatore_tid_allocati = 0;
    
    verifica_dim_bitmap_thread();
    
    #if DEBUG_THREAD
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[THR] Sottosistema inizializzato, MAX_THREADS_GLOBAL="));
    char buf[4];
    itoa(MAX_THREADS_GLOBAL, buf, 10);
    send_string(buf);
    send_string_P(P(", tid_liberi=0x"));
    
    ///provo dinamicamante ad aggiustare il tipo per mask
    #if MAX_THREADS_GLOBAL <= 8
    itoa(tid_liberi, buf, 16);
    #else
    itoa((uint16_t)tid_liberi, buf, 16);
    #endif
    
    send_string(buf);
    #else
    send_printf("\r\n[THR] Sottosistema inizializzato, MAX_THREADS_GLOBAL=%d, tid_liberi=0x%x", MAX_THREADS_GLOBAL, (uint16_t)tid_liberi);
    #endif
    #endif
}


static int alloca_tid(void) {
    if (contatore_tid_allocati >= MAX_THREADS_GLOBAL){  // verifica che non superaMAX_THREADS_GLOBAL      
        #if DEBUG_THREAD
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[THR] Errore: Numero massimo di thread raggiunto ("));
        char buf[4];
        itoa(MAX_THREADS_GLOBAL, buf, 10);
        send_string(buf);
        send_string_P(P(" thread)"));
        #else
        send_printf("\r\n[THR] Errore: Numero massimo di thread raggiunto (%d thread)", MAX_THREADS_GLOBAL);
        #endif
        #endif
        return -1;
    }


    for (int i = 0; i < MAX_THREADS_GLOBAL; i++) {
        if (tid_liberi & ((thread_bitmap_t)1 << i)) {
            tid_liberi &= ~((thread_bitmap_t)1 << i);       //vedo mappa per tid libero
            contatore_tid_allocati++;
            
            #if DEBUG_THREAD && DEBUG_ABILITATO
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[THR] Allocato TID "));
            char buf[4];
            itoa(i, buf, 10);
            send_string(buf);
            send_string_P(P(" ("));
            itoa(contatore_tid_allocati, buf, 10);
            send_string(buf);
            send_string_P(P("/"));
            itoa(MAX_THREADS_GLOBAL, buf, 10);
            send_string(buf);
            send_string_P(P(")"));
            #else
            send_printf("\r\n[THR] Allocato TID %d (%d/%d)", i, contatore_tid_allocati, MAX_THREADS_GLOBAL);
            #endif
            #endif
            
            return i;
        }
    }
    
    #if DEBUG_THREAD
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[THR] Errore: Nessun TID disponibile"));
    send_string_P(P("\r\n  tid_liberi=0x"));
    char buf[5];
    
    #if MAX_THREADS_GLOBAL <= 8
    itoa(tid_liberi, buf, 16);
    #else
    itoa((uint16_t)tid_liberi, buf, 16);
    #endif
    
    send_string(buf);
    send_string_P(P(" di "));
    itoa(MAX_THREADS_GLOBAL, buf, 10);
    send_string(buf);
    #else
    send_printf("\r\n[THR] Errore: Nessun TID disponibile, tid_liberi=0x%x/%d", (uint16_t)tid_liberi, MAX_THREADS_GLOBAL);
    #endif
    #endif
    
    return -1;
}


static void libera_tid(int tid) {
    if (tid >= 0 && tid < MAX_THREADS_GLOBAL) {
        if (tid_liberi & ((thread_bitmap_t)1 << tid)) {         //chek per double free
            #if DEBUG_THREAD
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[THR] Attenzione: TID "));
            char buf[4];
            itoa(tid, buf, 10);
            send_string(buf);
            send_string_P(P(" già libero!"));
            #else
            send_printf("\r\n[THR] Attenzione: TID %d già libero!", tid);
            #endif
            #endif
            return;
        }
        
        tid_liberi |= ((thread_bitmap_t)1 << tid);
        
        if (contatore_tid_allocati > 0) {
            contatore_tid_allocati--;
        }

        pool_threads[tid] = NULL;           //togli il riferimetno cosi da non causare fault di accesso
        
        #if DEBUG_THREAD && DEBUG_ABILITATO
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[THR] Liberato TID "));
        char buf[4];
        itoa(tid, buf, 10);
        send_string(buf);
        send_string_P(P(" ("));
        itoa(contatore_tid_allocati, buf, 10);
        send_string(buf);
        send_string_P(P("/"));
        itoa(MAX_THREADS_GLOBAL, buf, 10);
        send_string(buf);
        send_string_P(P(")"));
        #else
        send_printf("\r\n[THR] Liberato TID %d (%d/%d)", 
                   tid, contatore_tid_allocati, MAX_THREADS_GLOBAL);
        #endif
        #endif
    } else {
        #if DEBUG_THREAD
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[THR] Errore: Tentativo di liberare TID non valido "));
        char buf[4];
        itoa(tid, buf, 10);
        send_string(buf);
        #else
        send_printf("\r\n[THR] Errore: Tentativo di liberare TID non valido %d", tid);
        #endif
        #endif
    }
}

static uint8_t genera_prio_casuale(void) {
    return byte_casuale() % (MAX_PRIORITA + 1);
}

void thread_wrapper(void){          //[IMPORTANTE] questa e' ujna funzione che fa da layer per kernel v1.0 , v2.2, e v3.0






    thread_corrente->funzione();            // obj . func -> 


    
// qui non dovrebbe nemmeno arrivarci (?)
    #if DEBUG_THREAD
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[THR] T"));
    send_char('0' + thread_corrente->tid);
    send_string_P(P(" terminato! (via wrapper)"));
    #else
    send_printf("\r\n[THR] T%d terminato! (via wrapper)", thread_corrente->tid);
    #endif
    #endif
    
    termina_thread();
    
    richiedi_yield();       //per sicurezza, ridai in mano la situazione al kernel
    
    for(;;);        // nop
}

// Crea un nuovo thread
int crea_thread(thread_t *t, void (*fn)(void), uint8_t prio, uint8_t *stack_base) {
    uint8_t *stack_ptr;
    int tid;
    
    if (!t || !fn) {
        #if DEBUG_THREAD
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[THR] Errore: puntatori a thread o funzione nulli"));
        #else
        send_printf("\r\n[THR] Errore: puntatori a thread o funzione nulli");
        #endif
        #endif
        return -1;
    }
    
    tid = alloca_tid();
    if (tid < 0) {
        return -1;
    }
    
    if (prio == 0xFF){     
        prio = genera_prio_casuale();
    }
    
    if (!stack_base) {              //uso due tipi diversi di allocatore per stack,a seconda di config.h
        #if SLAB_STACK_ABILITATO
        stack_ptr = alloca_stack_slab();
        if (!stack_ptr) {
            #if DEBUG_THREAD
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[THR] Errore: impossibile allocare stack da slab"));
            #else
            send_printf("\r\n[THR] Errore: impossibile allocare stack da slab");
            #endif
            #endif
            
            libera_tid(tid);
            return -1;
        }
        #elif SLAB_BUF_ABILITATO
        stack_ptr = (uint8_t*)alloca_slab(DIM_STACK);
        if (!stack_ptr) {
            #if DEBUG_THREAD
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[THR] Errore: impossibile allocare stack da allocatore di buffer"));
            #else
            send_printf("\r\n[THR] Errore: impossibile allocare stack da allocatore di buffer");
            #endif
            #endif
            
            libera_tid(tid);
            return -1;
        }
        #else
        extern uint8_t stacks[MAX_PROCESSI][MAX_THREADS_PER_PROC][DIM_STACK];
        stack_ptr = NULL;

        //se arrivo qui , non ho trovato stack, con entrambi gli allocatori
        #if DEBUG_THREAD
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[THR] Errore: nessun allocatore stack configurato!"));
        #else
        send_printf("\r\n[THR] Errore: nessun allocatore stack configurato!");
        #endif
        #endif
        
        libera_tid(tid);
        return -1;
        #endif
    } else {
        stack_ptr = stack_base;
    }
    
    memset(t, 0, sizeof(thread_t));         //init tcb
    t->tid = tid;
    set_th_priority(t, prio);
    set_th_state(t, TH_PRONTO);
    t->base_stack = stack_ptr;
    t->funzione = fn;
    
    #if DEBUG_STACK
    memset(stack_ptr, STACK_FILL_BYTE, DIM_STACK);
    #endif
    
    t->puntatore_stack = stack_ptr + DIM_STACK - DIM_STACK_FRAME;
    
    uint8_t *sp = t->puntatore_stack;
    
    
    
    // qui mi ha aiutato l IA ,non ero sicuro su come scirerlo :
    uint16_t pc = (uint16_t)thread_wrapper; // Carica l'indirizzo della funzione thread_wrapper nel program counter
    *(sp++) = (uint8_t)(pc);        // Salva il byte basso del program counter (PCL) nello stack
    *(sp++) = (uint8_t)(pc >> 8);   // Salva il byte alto del program counter (PCH) nello stack

    // Imposta il registro di stato (SREG) con gli interrupt abilitati
    *(sp++) = 0x80;  // Imposta il bit I (interrupt globale) nel registro di stato SREG

    // Inizializza i registri generali R0-R31
    for (uint8_t i = 0; i < 32; i++) {
        // Inizializza tutti i registri generali a zero
        *(sp++) = 0;
    }

    
    pool_threads[tid] = t;
    
    #if PROFILING_ABILITATO && !OTTIMIZZA_DIM_TCB
    t->tempo_esecuzione = 0;
    #endif
    
    #if DEBUG_THREAD
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[THR] Creato thread T"));
    char buf[4];
    itoa(tid, buf, 10);
    send_string(buf);
    send_string_P(P(" prio="));
    itoa(prio, buf, 10);
    send_string(buf);
    send_string_P(P(" stack=0x"));
    itoa((uint16_t)stack_ptr, buf, 16);
    send_string(buf);
    #else
    send_printf("\r\n[THR] Creato thread T%d prio=%d stack=0x%x", 
               tid, prio, (uint16_t)stack_ptr);
    #endif
    #endif
    
    return tid;
}

void termina_thread(void) {
    #if DEBUG_THREAD
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[THR] Terminando thread T"));
    send_char('0' + thread_corrente->tid);
    #else
    send_printf("\r\n[THR] Terminando thread T%d", thread_corrente->tid);
    #endif
    #endif
    
    uint8_t tid = thread_corrente->tid;
    
    set_th_state(thread_corrente, TH_TERMINATO);    
    ready_mask &= ~(1 << tid);
    
    //dynamic free
    if (thread_corrente->base_stack) {
        #if SLAB_STACK_ABILITATO
        libera_stack_slab(thread_corrente->base_stack);
        thread_corrente->base_stack = NULL;
        #elif SLAB_BUF_ABILITATO
        libera_slab(thread_corrente->base_stack);
        thread_corrente->base_stack = NULL;
        #endif
    }
    
    //non libero il TID qui, perché il thread corrente e' ancora attivo fino a quando non viene fatto lo switch
    
    
    #if DEBUG_THREAD
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[THR] Thread T"));
    send_char('0' + tid);
    send_string_P(P(" in attesa di context switch..."));
    #else
    send_printf("\r\n[THR] Thread T%d in attesa di context switch...", tid);
    #endif
    #endif
    
    //compatibilita
    richiedi_yield();
    libera_tid(thread_corrente->tid);
    for(;;);
}
