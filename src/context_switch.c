#include "context_switch.h"
#include "scheduler.h"
#include <avr/interrupt.h>
#include <stdio.h>
#include "uart.h"
#include "config.h"
#include <avr/io.h>
#include <string.h> 
//



#if PROFILING_ABILITATO
#include "profiling.h"
#endif

extern thread_t *thread_corrente;

#if !defined(UART_H)            //senza di questa il firmware fallisce per qualche motivo (mi da errore dopo upload)
extern void send_string(const char *s);
#endif

extern void thread_wrapper(void);   //handler per gestione th

static volatile uint8_t stato_cambio_contesto = 0;  // 0 = normale 1 = switching 2 =resuming;

//thread idle fail-safe per gestire la corruzione dello stack          //recovery futura ?
extern void esegui_idle(void);
extern thread_t *pool_threads[];

// gestisce errori gravi dello stack passando al thread idle 
static void gestisci_errore_stack_grave(thread_t *thread_problematico) {
    #if CONTESTO_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[CS] CRITICO: Gestione errore grave stack per T"));
    send_char('0' + thread_problematico->tid);
    send_string_P(P(", passaggio a thread idle"));
    #else
    send_printf("\r\n[CS] CRITICO: Gestione errore grave stack per T%d, passaggio a thread idle", thread_problematico->tid);
    #endif
    #endif
    
    //trova posizione th idle in mem
    thread_t *thread_idle = NULL;
    for (int i = MAX_THREADS_GLOBAL - 1; i >= 0; i--) {
        if (pool_threads[i] && pool_threads[i]->funzione == esegui_idle) {
            thread_idle = pool_threads[i];
            break;
        }
    }
    if (thread_idle) {
        set_th_state(thread_problematico, TH_TERMINATO);        //termino th danneggiato
        context_switch(thread_idle);        // passo a th idle sistema
    } else {
        //non dovrebbe arrivare qui , arriva solo se th idle terminato (critico)
        cli();
        for(;;);//loop
    }
}

// Inizializza un marcatore per il contesto principale
void init_main_context(void) {
    #if CONTESTO_DEBUG
    send_string_P(P("\r\n[CS] Inizializzazione contesto principale"));
    #endif
    stato_cambio_contesto = 0;
}

void save_context(uint16_t *saved_sp) {
    // legge SP direttamente dai registri MCU
    uint16_t sp_corrente = ((uint16_t)SPH << 8) | SPL;
    *saved_sp = sp_corrente;
    
    #if CONTESTO_DEBUG
    send_string_P(P("\r\n[CS] Salvato SP=0x"));
    char buf_hex[5];
    snprintf(buf_hex, 5, "%04x", sp_corrente);
    send_string(buf_hex);
    /*
    Durante il context switching, non verifico stack pointer perché lo SP potrebbe puntare temporaneamente fuori dallo stack
    del thread per via delle chiamate di funzione in corso
    
    */
    #endif
}

void restore_context(uint16_t sp) {
    #if CONTESTO_DEBUG
    thread_t *thread_da_controllare = thread_corrente;
    
    //se thread_corrente è NULL, non facciamo alcun controllo
    if (thread_da_controllare && thread_da_controllare->base_stack) {
        uintptr_t base_stack = (uintptr_t)thread_da_controllare->base_stack;
        uintptr_t cima_stack = base_stack + DIM_STACK - 1;
        uintptr_t indirizzo_sp = (uintptr_t)sp;
        
        //check debug corrupt



        // Verifica che SP sia entro i limiti dello stack (SP può essere SOTTO base_stack) deve rimanere sopra il punto valido più basso (base_stack - DIM_STACK_FRAME per sicurezza) e non deve superare la cima dello stack
        if (indirizzo_sp < (base_stack - DIM_STACK_FRAME) || indirizzo_sp > cima_stack) {
            send_string_P(P("\r\n[CS] ATTENZIONE: Ripristino SP non valido=0x"));
            char buf_hex[5];
            snprintf(buf_hex, 5, "%04x", sp);
            send_string(buf_hex);
            send_string_P(P(" Thread=T"));
            send_char('0' + thread_da_controllare->tid);
            send_string_P(P(" Base=0x"));
            snprintf(buf_hex, 5, "%04x", (uint16_t)base_stack);
            send_string(buf_hex);
            send_string_P(P(" Fondo=0x"));
            snprintf(buf_hex, 5, "%04x", (uint16_t)(base_stack - DIM_STACK_FRAME));
            send_string(buf_hex);
            send_string_P(P(" Cima=0x"));
            snprintf(buf_hex, 5, "%04x", (uint16_t)cima_stack);
            send_string(buf_hex);
            
            // check sicurezza se SP è gravemente fuori dai limiti  interrompi
            if (indirizzo_sp < (base_stack - DIM_STACK_FRAME - 32) || indirizzo_sp > (cima_stack + 32)) {
                send_string_P(P("\r\n[CS] CRITICO: Ripristino SP gravemente fuori dai limiti, sistema bloccato"));
                cli(); 
                for(;;);
            }
        }
    }
    #endif
    
    //imposta SP direttamente nei registri MCU
    SPL = (uint8_t)(sp & 0xFF);     //spl low byte, h high
    SPH = (uint8_t)(sp >> 8);
    
    #if CONTESTO_DEBUG
    send_string_P(P("\r\n[CS] Ripristinato SP=0x"));
    char buf_hex[5];
    snprintf(buf_hex, 5, "%04x", sp);
    send_string(buf_hex);
    #endif
}

void context_switch(thread_t *next) {
    thread_t *prev = thread_corrente;
    
    if (!next) {        //check th null
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[CS] ERRORE: Tentativo di passaggio a thread NULL"));
        #else
        send_printf("\r\n[CS] ERRORE: Tentativo di passaggio a thread NULL");
        #endif
        return;
    }
    
    //verifica se lo stack del th valido (corruption dovuto a context ?)
    if (!next->base_stack || !next->puntatore_stack) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[CS] ERRORE: Thread T"));
        send_char('0' + next->tid);
        send_string_P(P(" ha uno stack non valido!"));
        #else
        send_printf("\r\n[CS] ERRORE: Thread T%d ha uno stack non valido", next->tid);
        #endif
        return;
    }
    
    #if CONTESTO_DEBUG
    send_string_P(P("\r\n[CS] DBG: Prossimo T"));
    send_char('0' + next->tid);
    send_string_P(P(" stack@0x"));
    char buf_hex[5];
    snprintf(buf_hex, 5, "%04x", (uint16_t)next->puntatore_stack);
    send_string(buf_hex);
    send_string_P(P(" base@0x"));
    snprintf(buf_hex, 5, "%04x", (uint16_t)next->base_stack);
    send_string(buf_hex);
    send_string_P(P(" dimensione="));
    snprintf(buf_hex, 5, "%d", DIM_STACK);
    send_string(buf_hex);
    send_string_P(P(" byte"));
    


    //verifica che il puntatore dello stack sia allineato correttamente (evita sbalzi nello switch)
    if ((uint16_t)next->puntatore_stack & 0x0001) {
        send_string_P(P(" ATTENZIONE: Stack non allineato"));
    }
    #endif
    
    uintptr_t base_stack = (uintptr_t)next->base_stack;
    uintptr_t cima_stack = base_stack + DIM_STACK - 1;
    uintptr_t fondo_sicuro = base_stack - DIM_STACK_FRAME;
    
    #if CONTESTO_DEBUG
    if (base_stack < 0x100 || base_stack > 0x8FF) {
        send_string_P(P(" ATTENZIONE: Stack potrebbe essere fuori dalla SRAM"));            //non posso esserne sicuro (asan)
    }
    
    //controllo aggiuntivo per i limiti dello stack
    send_string_P(P("\r\n[CS] Limiti stack: Base=0x"));
    snprintf(buf_hex, 5, "%04x", (uint16_t)base_stack);
    send_string(buf_hex);
    send_string_P(P(" FondoSicuro=0x"));
    snprintf(buf_hex, 5, "%04x", (uint16_t)fondo_sicuro);
    send_string(buf_hex);
    send_string_P(P(" Cima=0x"));
    snprintf(buf_hex, 5, "%04x", (uint16_t)cima_stack);
    send_string(buf_hex);
    #endif
    
    //prima esecuzione verifico se stack_ptr è posizionato correttamente        //.old
    if (!next->avviato) {
        uintptr_t sp_previsto = base_stack + DIM_STACK - DIM_STACK_FRAME;       
        if (sp_previsto & 0x0001) {
            sp_previsto--;
        }
        
        #if CONTESTO_DEBUG
        if ((uintptr_t)next->puntatore_stack != sp_previsto) {
            send_string_P(P("\r\n[CS] ATTENZIONE: Discrepanza SP alla prima esecuzione! Previsto 0x"));
            snprintf(buf_hex, 5, "%04x", (uint16_t)sp_previsto);
            send_string(buf_hex);
            send_string_P(P(" Ottenuto 0x"));
            snprintf(buf_hex, 5, "%04x", (uint16_t)next->puntatore_stack);
            send_string(buf_hex);
            next->puntatore_stack = (uint8_t*)sp_previsto;
            send_string_P(P(" - Correzione"));
        }
        #else
        if ((uintptr_t)next->puntatore_stack != sp_previsto) {
            next->puntatore_stack = (uint8_t*)sp_previsto;
        }
        #endif
    }
    
    //se il th e corrotto, correggi 
    uintptr_t indirizzo_sp;
    if (!next->avviato) {
        indirizzo_sp = (uintptr_t)next->puntatore_stack;
    } else {
        indirizzo_sp = (uintptr_t)next->sp_salvato;
    }
    

    if (indirizzo_sp > cima_stack + 32 || indirizzo_sp < fondo_sicuro - 32) {
        #if CONTESTO_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[CS] ERRORE GRAVE: Thread T"));
        send_char('0' + next->tid);
        send_string_P(P(" ha SP (0x"));
        char buf_hex[5];
        snprintf(buf_hex, 5, "%04x", (uint16_t)indirizzo_sp);
        send_string(buf_hex);
        send_string_P(P(") gravemente fuori dai limiti: [0x"));
        snprintf(buf_hex, 5, "%04x", (uint16_t)fondo_sicuro);
        send_string(buf_hex);
        send_string_P(P("-0x"));
        snprintf(buf_hex, 5, "%04x", (uint16_t)cima_stack);
        send_string(buf_hex);
        send_string_P(P("]"));
        #else
        send_printf("\r\n[CS] ERRORE GRAVE: Thread T%d ha SP (0x%04x) gravemente fuori dai limiti: [0x%04x-0x%04x]",
                  next->tid, (uint16_t)indirizzo_sp, (uint16_t)fondo_sicuro, (uint16_t)cima_stack);
        #endif
        #endif
        
        //passa al thread idle
        gestisci_errore_stack_grave(next);
        return;
    }
    
    cli();
    
    #if SCHEDULER_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[CS] Passo a T"));
    send_char('0' + next->tid);
    #else
    send_printf("\r\n[CS] Passo a T%d", next->tid);
    #endif
    #endif
    
    // ! thread precedente, segna self come in esecuzione e ritorna
    if (!prev || prev == next) {
        thread_corrente = next;
        set_th_state(next, TH_IN_ESECUZIONE);
        
        #if PROFILING_ABILITATO
        registra_cs_in_profiling(next->tid);
        #endif
        
        sei();
        return;
    }
    
    if (prev) {
        save_context(&prev->sp_salvato);
        
        #if SCHEDULER_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[CS] Pronto T"));
        send_char('0' + prev->tid);
        #else
        send_printf("\r\n[CS] Pronto T%d", prev->tid);
        #endif
        #endif
        
        #if PROFILING_ABILITATO
        registra_cs_out_profiling(prev->tid);
        #endif
    }
    
    // update il puntatore globale al thread e lo stato del thread PRIMA di fare il ripristino del context
    thread_corrente = next;
    set_th_state(next, TH_IN_ESECUZIONE);
    
    #if PROFILING_ABILITATO
    registra_cs_in_profiling(next->tid);
    #endif
    
    if (!next->avviato) {
        #if CONTESTO_DEBUG
        send_string_P(P("\r\n[CS] Prima esecuzione T"));
        send_char('0' + next->tid);
        
        // Debug: verifica che lo stack non sia corrotto o non allineato
        uintptr_t puntatore_stack = (uintptr_t)next->puntatore_stack;
        
        if (puntatore_stack > cima_stack || puntatore_stack < fondo_sicuro) {
            send_string_P(P(" CRITICO: SP iniziale fuori dall'intervallo sicuro dello stack!"));
            send_string_P(P("\r\n  Previsto: 0x"));
            char buf_hex[5];
            uintptr_t sp_previsto = base_stack + DIM_STACK - DIM_STACK_FRAME;
            if (sp_previsto & 0x0001) {
                sp_previsto--;
            }
            snprintf(buf_hex, 5, "%04x", (uint16_t)sp_previsto);
            send_string(buf_hex);
            send_string_P(P(" Ottenuto: 0x"));
            snprintf(buf_hex, 5, "%04x", (uint16_t)puntatore_stack);
            send_string(buf_hex);
            
            next->puntatore_stack = (uint8_t*)sp_previsto;      // poteri eliminare l if sopra, ma ogni tanto si corrompe, e non so perche
            puntatore_stack = sp_previsto;
            
            send_string_P(P("Cp orretto"));
        }
        #endif
        next->avviato = 1;
        
        restore_context((uint16_t)(next->puntatore_stack));
        sei();
        
        #if CONTESTO_DEBUG
        send_string_P(P("\r\n[CS] DBG: Chiamata a thread_wrapper()"));
        #endif
        
        thread_wrapper();


        //wormhole, non dovrebbe arrivarci qua
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[CS] ERRORE: Thread ritornato dal wrapper"));
        #else
        send_printf("\r\n[CS] ERRORE: Thread ritornato dal wrapper");
        #endif
        for(;;);//se satck corrotto, evito che il thread faccia altro -> TODO , recovery func error
    }
    else {
        #if CONTESTO_DEBUG
        send_string_P(P("\r\n[CS] Ripristino T"));
        send_char('0' + next->tid);
        send_string_P(P(" SP=0x"));
        char buf_hex[5];
        snprintf(buf_hex, 5, "%04x", next->sp_salvato);
        send_string(buf_hex);
        
        uintptr_t sp_salvato = (uintptr_t)next->sp_salvato;
        
        if (sp_salvato > cima_stack || sp_salvato < fondo_sicuro) {
            send_string_P(P(" CRITICO: SP salvato fuori dall'intervallo sicuro dello stack"));
        }
        #endif
        restore_context(next->sp_salvato);
        sei();
        return;
    }
}
