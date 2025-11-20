#include <avr/sleep.h>
#include "scheduler.h"
#include "context_switch.h"
#include "interrupts.h"
#include "semaphore.h"
#include "uart.h"
#include "config.h"
#include "idle.h"
#include "board.h"
#include "thread.h"
#include "stack_monitor.h"



#if PROFILING_ABILITATO
#include "profiling.h"
#endif


#include <avr/pgmspace.h>
#include <avr/interrupt.h>      //TODO riscrivere interrup.h
#include <stdlib.h>


thread_bitmap_t ready_mask = 0;
thread_bitmap_t maschere_priorita_ready[MAX_PRIORITA + 1];
thread_t *thread_corrente = NULL;
volatile uint32_t tick_sistema = 0;
volatile uint8_t cicli_idle_sistema = 0;
static uint8_t risparmio_energia_flag = GESTIONE_ENERGIA_ABILITATA;

extern thread_t *pool_threads[];

static uint8_t trova_primo_bit_impostato(thread_bitmap_t valore) {
    #if MAX_THREADS_GLOBAL <= 8
    // tabella lookup, più veloce di cicli, per primo bit
    static const uint8_t lut[16] PROGMEM = {0,0,1,0,2,0,1,0,3,0,1,0,2,0,1,0};
    
    uint8_t alto = (valore & 0xF0) !=0;
    uint8_t indice = alto ? (valore >>4) : valore;
    return alto ? 4 + pgm_read_byte(&lut[indice &0x0F]) : pgm_read_byte(&lut[indice &0x0F]);
    
    #elif MAX_THREADS_GLOBAL <= 16
    // per uint16_t, controllo bit bassi e alti singolarmente
    static const uint8_t lut[16] PROGMEM = {0,0,1,0,2,0,1,0,3,0,1,0,2,0,1,0};
    
    if(valore & 0x00FF) {
        // bit nei  8 bit inferiori
        uint8_t byte_basso = valore & 0xFF;
        uint8_t nibble_alto = (byte_basso & 0xF0) !=0;
        uint8_t indice = nibble_alto ? (byte_basso >>4) : byte_basso;
        return nibble_alto ? 4 + pgm_read_byte(&lut[indice & 0x0F]) : pgm_read_byte(&lut[indice &0x0F]);
    } else {
        // bit nei 8 bit superiori
        uint8_t byte_alto = (valore >>8) & 0xFF;
        uint8_t nibble_alto = (byte_alto & 0xF0) !=0;
        uint8_t indice = nibble_alto ? (byte_alto >>4) : byte_alto;
        return 8 + (nibble_alto ? 4 + pgm_read_byte(&lut[indice &0x0F]) : pgm_read_byte(&lut[indice &0x0F]));
    }
    
    #else
    // tipi più grandi, loop bit per bit fino a trovare primo impostato
    for(uint8_t i=0;i<MAX_THREADS_GLOBAL;i++){
        if(valore & ((thread_bitmap_t)1 << i)){
            return i;
        }
    }
    return 0; // non dovrebbe accadere nessun bit impostato
    #endif
}



void inizializza_scheduler(void) {
    inizializza_interrupt();
    thread_corrente = NULL;
    tick_sistema = 0;
    cicli_idle_sistema = 0;
    risparmio_energia_flag = GESTIONE_ENERGIA_ABILITATA;
    
    // prepara maschere priorità, azzera ready_mask
    ready_mask = 0;
    for (uint8_t i = 0; i <= MAX_PRIORITA; i++) {
        maschere_priorita_ready[i] = 0;
    }

    for (uint8_t i = 0; i < MAX_THREADS_GLOBAL; i++) {
        pool_threads[i] = NULL;
    }
    
    // controlla dimensione thread_bitmap_t per debug
    #if DEBUG_ABILITATO && THREAD_DEBUG
    if (MAX_THREADS_GLOBAL > (sizeof(thread_bitmap_t) * 8)) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[SCH] ATTENZIONE: thread_bitmap_t troppo piccola per MAX_THREADS_GLOBAL!"));
        send_string_P(P("\r\n  dimensione bitmap = "));
        char buf[4];
        itoa(sizeof(thread_bitmap_t) * 8, buf, 10);
        send_string(buf);
        send_string_P(P(" bit, MAX_THREADS_GLOBAL = "));
        itoa(MAX_THREADS_GLOBAL, buf, 10);
        send_string(buf);
        #else
        send_printf("\r\n[SCH] ATTENZIONE: thread_bitmap_t troppo piccola per MAX_THREADS_GLOBAL!");
        send_printf("\r\n  dimensione bitmap = %d bit, MAX_THREADS_GLOBAL = %d", 
                   (int)(sizeof(thread_bitmap_t) * 8), MAX_THREADS_GLOBAL);
        #endif
    }
    #endif

    #if STACK_DEBUG
    inizializza_stack_monitor();
    #endif

    #if PROFILING_ABILITATO
    inizializza_profiling();
    #endif
}

void aggiungi_a_scheduler(thread_t *t) {
    if (t && get_th_state(t) == TH_PRONTO) {
        if (t->tid >= MAX_THREADS_GLOBAL) {
            #if DEBUG_ABILITATO && SCHEDULER_DEBUG
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[SCH] ERRORE: TID fuori intervallo: "));
            char buf[4];
            itoa(t->tid, buf, 10);
            send_string(buf);
            send_string_P(P(" >= "));
            itoa(MAX_THREADS_GLOBAL, buf, 10);
            send_string(buf);
            #else
            send_printf("\r\n[SCH] ERRORE: TID fuori intervallo: %d >= %d", t->tid, MAX_THREADS_GLOBAL);
            #endif
            #endif
            return;
        }
        
        pool_threads[t->tid] = t;
        ready_mask |= ((thread_bitmap_t)1 << t->tid);
        
        uint8_t priorita = get_th_priority(t);
        if (priorita > MAX_PRIORITA) {
            #if DEBUG_ABILITATO && SCHEDULER_DEBUG
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[SCH] ATTENZIONE: Priorità limitata "));
            char buf[4];
            itoa(priorita, buf, 10);
            send_string(buf);
            send_string_P(P(" a MAX_PRIORITA ("));
            itoa(MAX_PRIORITA, buf, 10);
            send_string(buf);
            send_string_P(P(")"));
            #else
            send_printf("\r\n[SCH] ATTENZIONE: Priorità limitata %d a MAX_PRIORITA (%d)", priorita, MAX_PRIORITA);
            #endif
            #endif
            priorita = MAX_PRIORITA;
            set_th_priority(t, priorita);
        }
        
        maschere_priorita_ready[priorita] |= ((thread_bitmap_t)1 << t->tid);
        cicli_idle_sistema = 0;
        
        #if SCHEDULER_DEBUG
        #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[S] Aggiunto T"));
            send_char('0' + t->tid);
            send_string_P(P(" P"));
            send_char('0' + get_th_priority(t));
            send_string_P(P(" mask=0x"));       //ready mash per debug
            char hex_buf[5];
            #if MAX_THREADS_GLOBAL <= 8
            //gestisce bitmap uint8_t
            itoa(ready_mask, hex_buf, 16);
            #else
            itoa((uint16_t)ready_mask, hex_buf, 16);            //da rivedere
            #endif
            send_string(hex_buf);
        #else
            send_printf("\r\n[S] Aggiunto T%d P%d mask=0x%x", t->tid, get_th_priority(t), (uint16_t)ready_mask);
        #endif
        #endif
    }
}

void accoda_thread(thread_t *t) {
    if (!t) return;

    cicli_idle_sistema = 0;

    set_th_state(t, TH_PRONTO);
    ready_mask |= ((thread_bitmap_t)1 << t->tid);

    //update priorita    
    uint8_t priorita = get_th_priority(t);
    for (uint8_t i = 0; i <= MAX_PRIORITA; i++) {
        maschere_priorita_ready[i] &= ~((thread_bitmap_t)1 << t->tid);
    }
    maschere_priorita_ready[priorita] |= ((thread_bitmap_t)1 << t->tid);
    
    #if SCHEDULER_DEBUG
    #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[S] Pronto T"));
        send_char('0' + t->tid);
    #else
        send_printf("\r\n[S] Pronto T%d", t->tid);
    #endif
    #endif
}


thread_t *trova_prossimo_thread(void) {
    if (!ready_mask) return NULL;   
    for (uint8_t prio = 0; prio <= MAX_PRIORITA; prio++) {
        thread_bitmap_t maschera_prio = maschere_priorita_ready[prio];          //uso la macher aper evitare di dover ciclare e trovare il th a miglior priorita
        if (maschera_prio) {
            uint8_t tid = trova_primo_bit_impostato(maschera_prio);
            if (tid < MAX_THREADS_GLOBAL && pool_threads[tid]) {
                return pool_threads[tid];
            }
        }
    }
    
    return NULL;        //devo fare check per null, cosi da entrare in idle,check sem_t per coda anche
}







void tick_scheduler(void){
    tick_sistema++;
    #if PROFILING_ABILITATO
    if (thread_corrente) {
        registra_tick_profiling(thread_corrente->tid);
    }
    #endif
    
    gestore_tick_sem(); //timeout check
    
    #if STACK_DEBUG
    tick_monitor_stack();           //per verificare corruzione
    #endif
    
    if (!ready_mask) {
        cicli_idle_sistema++;   
        if (risparmio_energia_flag && cicli_idle_sistema >= SISTEMA_IDLE_MS) {          //sistema idle => thread idle +> sistema attivo
            if (check_idle()) {
                #if SCHEDULER_DEBUG && ULTRA_SHORT_DEBUG
                if (cicli_idle_sistema == SISTEMA_IDLE_MS) {
                    #if USA_STRINGHE_PROGMEM
                    send_string_P(P("\r\n[S] Sistema inattivo"));
                    #else
                    send_printf("\r\n[S] Sistema inattivo");
                    #endif
                }
                #endif
            }
        }
        
        #if PROFILING_ABILITATO
        report_profiling_se_scaduto();
        #endif
        
        return;
    }
    
    // si svelglia => reset 
    cicli_idle_sistema = 0;
    thread_t *prossimo = trova_prossimo_thread();
    if (!prossimo) return;
    
    if (!thread_corrente || get_th_priority(prossimo) < get_th_priority(thread_corrente) || get_th_state(thread_corrente) != TH_IN_ESECUZIONE || prossimo != thread_corrente) {
        ready_mask &= ~((thread_bitmap_t)1 << prossimo->tid);
        maschere_priorita_ready[get_th_priority(prossimo)] &= ~((thread_bitmap_t)1 << prossimo->tid);       //lanicio il th,ma prima lo rimuovo dalla maschera, cosi che anche in caso di interruzioni, al massimo non lo ri esegue (anche se va perso)
        
        #if SCHEDULER_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[S] Preemption a T"));
        send_char('0' + prossimo->tid);
        send_string_P(P(" P"));
        send_char('0' + get_th_priority(prossimo));
        #else
        send_printf("\r\n[S] Preemption a T%d P%d", prossimo->tid, get_th_priority(prossimo));
        #endif
        #endif
        
        context_switch(prossimo);       // sched preemptive
    }
    
    #if PROFILING_ABILITATO
    report_profiling_se_scaduto();
    #endif
}

void richiedi_yield(void) {     //layer di compatibilita per kernel v1.3 
    cli();
    tick_scheduler();
    sei();
}

void avvia_scheduler(thread_t *primo) {
    if (!primo) {       //avvio primo th +> cedreil comando al th dopo
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[S] ERRORE: Impossibile avviare con thread NULL!"));
        #else
        send_printf("\r\n[S] ERRORE: Impossibile avviare con thread NULL!");
        #endif
        return;
    }
    
    set_th_state(primo, TH_IN_ESECUZIONE);
    thread_corrente = primo;
    
    #if SCHEDULER_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[S] Avvio thread T"));
    send_char('0' + primo->tid);
    #else
    send_printf("\r\n[S] Avvio thread T%d", primo->tid);
    #endif
    #endif
    
    sei();
    thread_wrapper();
    

    //la gestione passa a gli altri thread, qui non dovrebbe succedere che torna,altrimenti ha fatto overflow
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[S] ERRORE: Thread wrapper è ritornato!"));
    #else
    send_printf("\r\n[S] ERRORE: Thread wrapper è ritornato!");
    #endif
    
    for(;;);        //ultima spiaggia cosi che evita di corrompe tutto arduino
}

uint32_t ottieni_tick_sistema(void) {
    return tick_sistema;
}

void imposta_risparmio_energia(uint8_t abilitato) {
    risparmio_energia_flag = abilitato ? 1 : 0;
}

uint8_t risparmio_energia_abilitato(void) {
    return risparmio_energia_flag;
}

void aggiorna_priorita_scheduler(thread_t *t, uint8_t nuova_priorita) {
    if (!t || nuova_priorita > MAX_PRIORITA) {
        return;
    }
    
    cli();
    
    //rimuovi il thread dalle mask vecchie
    uint8_t vecchia_priorita = get_th_priority(t);
    if (vecchia_priorita != nuova_priorita) {
        maschere_priorita_ready[vecchia_priorita] &= ~((thread_bitmap_t)1 << t->tid);
        
        set_th_priority(t, nuova_priorita);
        
        if (get_th_state(t) == TH_PRONTO) {
            maschere_priorita_ready[nuova_priorita] |= ((thread_bitmap_t)1 << t->tid);
        }
        
        #if SCHEDULER_DEBUG && !SHORT_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[S] Prio T"));
        send_char('0' + t->tid);
        send_string_P(P(": "));
        send_char('0' + vecchia_priorita);
        send_string_P(P("->"));
        send_char('0' + nuova_priorita);
        #else
        send_printf("\r\n[S] Prio T%d: %d->%d", t->tid, vecchia_priorita, nuova_priorita);
        #endif
        #endif
    }
    
    sei();
}
