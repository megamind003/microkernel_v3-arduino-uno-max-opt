#include "stack_monitor.h"
#include "uart.h"
#include "scheduler.h"
#include "config.h"



#if SLAB_BUF_ABILITATO
#include "slab.h"
#endif
#if SLAB_STACK_ABILITATO
#include "stack_slab.h"
#endif



//#include "stddeff"
#include <avr/pgmspace.h>
#include <stdlib.h>

static uint32_t ultimo_tick_monitor = 0;

void inizializza_stack_monitor(void) {
    ultimo_tick_monitor = 0;    
    #if STACK_DEBUG
    send_string_P(P("\r\n[STACK] Monitor inizializzato"));
    #endif
}

uint16_t byte_liberi_stack(thread_t *t) {
    if (!t || !t->base_stack)return 0;
    if (!t->avviato) {
        return DIM_STACK;       //ovviametne se il thread non e' stato ancora avviato, lo stack deve essere pulito no? (gia pulito con memset 0)
    }
    
    uint16_t byte_usati;
    
    if (t == thread_corrente) {
        uint16_t sp_corrente = ((uint16_t)SPH << 8) | SPL;          //uso il registro per leggere sp,perche lo stack cresce verso l alto 
        uintptr_t fondo_effettivo = (uintptr_t)(t->base_stack) - DIM_STACK_FRAME;   //immagino una pila, per calcolare faccio la sottrazione (cresce verso basso)
        if ((uintptr_t)sp_corrente < fondo_effettivo){  //se sp fuori , e' un problema // TOOD gestire recovery immagine corrotta  
            #if STACK_DEBUG
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[STACK] CRITICO: T"));
            send_char('0' + t->tid);
            send_string_P(P(" SP sotto il fondo effettivo!"));
            #else
            send_printf("\r\n[STACK] CRITICO: T%d SP sotto il fondo effettivo!", t->tid);
            #endif
            #endif
            
            return 0;           //overflow,lo uso perche sono 0 i byte rimasti ,altrimenti ret num bytes
        }
        
        byte_usati = ((uintptr_t)(t->base_stack) + DIM_STACK - 1) - (uintptr_t)sp_corrente;
    } else {
        uintptr_t fondo_effettivo = (uintptr_t)(t->base_stack) - DIM_STACK_FRAME;        
        if ((uintptr_t)t->sp_salvato < fondo_effettivo) {       //check sp funzionante
            #if STACK_DEBUG
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[STACK] CRITICO: T"));
            send_char('0' + t->tid);
            send_string_P(P(" SP salvato sotto il fondo effettivo!"));
            #else
            send_printf("\r\n[STACK] CRITICO: T%d SP salvato sotto il fondo effettivo!", t->tid);
            #endif
            #endif
            
            return 0;
        }
        
        byte_usati = ((uintptr_t)(t->base_stack) + DIM_STACK - 1) - (uintptr_t)t->sp_salvato;
    }
    
    uint16_t spazio_utilizzabile_totale = DIM_STACK + DIM_STACK_FRAME;
    uint16_t byte_liberi = (byte_usati >= spazio_utilizzabile_totale) ? 0 : spazio_utilizzabile_totale - byte_usati;
    
    //sto pericolosamente vicino ai limiti di bound (check config.h.bak)
    #if STACK_DEBUG
    #define SOGLIA_CRITICA_STACK (DIM_STACK_FRAME + 8)
    if (byte_liberi < SOGLIA_CRITICA_STACK && t->avviato) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STACK] ATTENZIONE: Stack di T"));
        send_char('0' + t->tid);
        send_string_P(P(" criticamente basso! Solo "));
        char buf[4];
        itoa(byte_liberi, buf, 10);
        send_string(buf);
        send_string_P(P(" byte liberi"));
        #else
        send_printf("\r\n[STACK] ATTENZIONE: Stack di T%d criticamente basso! Solo %d byte liberi", t->tid, byte_liberi);
        #endif
    }
    #endif
    
    return byte_liberi;
}

uint8_t percentuale_utilizzo_stack(thread_t *t) {           //da rivedere
    if (!t || !t->base_stack) return 0;

    uint16_t byte_liberi = byte_liberi_stack(t);
    uint16_t spazio_utilizzabile_totale = DIM_STACK + DIM_STACK_FRAME;      //uinmt_32 se troppi th
    
    uint32_t percentuale_libera = ((uint32_t)byte_liberi * 100) / spazio_utilizzabile_totale;   //long
    
    if (percentuale_libera > 100) {         // mi e' succeso che stampasse 134%... non capisco perche...
        return 0;                           //probabilmente lo sp che si e' spostato sulla posiszione a cui puntava un secondo sp (????)
    }
    
    return 100 - (uint8_t)percentuale_libera;
}

void tick_monitor_stack(void) {
    uint32_t tick_corrente = ottieni_tick_sistema();    
    if (tick_corrente - ultimo_tick_monitor >= INTERVALLO_MONITOR_STACK) {
        ultimo_tick_monitor = tick_corrente;
        
        #if STACK_DEBUG
        stampa_utilizzo_stack();
        #endif
    }
}

void stampa_utilizzo_stack(void) {
    #if STACK_DEBUG && USA_STRINGHE_PROGMEM
    
    send_string_P(P("\r\n[STACK] Rapporto utilizzo:"));
    
    uint8_t thread_attivi = 0;
    uint16_t totale_libero = 0;
    
    for (uint8_t i = 0; i < MAX_THREADS_GLOBAL; i++) {          //todo usare mask per ottimizzare
        thread_t *t = pool_threads[i];
        if (t && get_th_state(t) != TH_TERMINATO && t->base_stack != NULL) {
            thread_attivi++;
            uint8_t percentuale_utilizzo = percentuale_utilizzo_stack(t);
            uint16_t libero = byte_liberi_stack(t);
            totale_libero += libero;
            
            //th
            send_string_P(P("\r\n  T"));
            send_char('0' + t->tid);
            send_string_P(P(": "));
            
            //100% => str
            char pct[4];  // fino a 100% + NULL
            itoa(percentuale_utilizzo, pct, 10);
            send_string(pct);
            
            send_string_P(P("% usato ("));
            
            char bytes[5]; //idelamente qui dipenda dalla memria del sistema, ma ho contato 2 kb di ram... (2048 + NULL)
            itoa(libero, bytes, 10);
            send_string(bytes);
            
            send_string_P(P(" byte liberi)"));
        }
    }
    
    if (thread_attivi > 0) {
        send_string_P(P("\r\n  Totale: "));     // da accorpare ?
        
        char avg[4];        
        uint8_t percentuale_libera_media = (totale_libero * 100) / (thread_attivi * DIM_STACK);
        itoa(100 - percentuale_libera_media, avg, 10);
        send_string(avg);
        
        send_string_P(P("% medio usato, "));
        char totale[6];  
        itoa(totale_libero, totale, 10);
        send_string(totale);
        
        send_string_P(P(" byte liberi"));
    }
    
#if SLAB_BUF_ABILITATO
    stampa_statistiche_slab();
#endif

#if SLAB_STACK_ABILITATO
    stampa_statistiche_slab_stack();
#endif

    #endif
} 