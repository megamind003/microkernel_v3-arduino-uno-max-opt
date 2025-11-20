#include "config.h"
#include "board.h"
#include "uart.h"
#include "scheduler.h"
#include "thread.h"
#include "process.h"
#include "semaphore.h"
#include "idle.h"
#include "interrupts.h"
#include "stack_monitor.h"
#include "syscall.h"



#if SLAB_BUF_ABILITATO
#include "slab.h"
#endif
#if SLAB_STACK_ABILITATO
#include "stack_slab.h"
#endif
#if PROFILING_ABILITATO
#include "profiling.h"
#endif



// todo , da rifare le lib per consumare meno spazio
#include <stdio.h>
#include <util/delay.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>
#include <avr/io.h>
#include <avr/power.h>
#include <errno.h>


// Variabile globale non inizializzata posizionata in una sezione ".noinit" -> valore reg MCUSR (microcontroller status reg)
static uint8_t mcusr_mirror __attribute__ ((section (".noinit")));

//void get_mcusr(void) __attribute__((naked)) __attribute__((section(".init3"))){return }

void get_mcusr(void) {
    
    mcusr_mirror = MCUSR;
    //serve per debug nel caso di riavvio del arduino

    //azzero 
    MCUSR = 0;
    wdt_disable();
}


extern void inizializza_subsistema_thread(void);



void rilevamento_reset_precoce(void){       //arduino riavviato (per corruzzione stack , mem, o firmware corrotto)
    //watchdog già disabilitato in get_mcusr(),ma nel caso lo disabilito di nuovo lo stesso per sicurezza
    cli();


    wdt_reset();
    

    //sto preparando la cpu 
    WDTCSR |= (1<<WDCE) | (1<<WDE);  //bit di modifica WD
    WDTCSR = 0x00;
    EIFR = 0xFF;
    PCIFR = 0xFF;
    
    sei();
}

void thread_principale(void);
void thread_lavoratore(void);
void esegui_idle(void);

// genera byte casuali per le priorita, non volevo importare tutto rand
static uint8_t byte_casuale(void) {
    static uint16_t seme = 0xA379;      //puo esse qualunque cosa
    uint8_t lsb = seme & 1;
    seme >>= 1;
    if (lsb) {
        seme ^= 0xB400; // Polinomio x^16 + x^14 + x^13 + x^11 + 1 (meglio taylor?)
    }
    return (uint8_t)(seme & 0xFF);
}



static void (*scegli_fn_ingresso(uint8_t id_processo, uint8_t id_thread))(void) {       //assegna a ogni th una funzione 
    //il primo thread del primo processo è thread_principale
    if (id_processo == 0 && id_thread == 0) {
        return thread_principale;
    } 
    //lultimo thread dell'ultimo processo è il thread idle
    else if (id_processo == MAX_PROCESSI - 1 && id_thread == MAX_THREADS_PER_PROC - 1) {
        return esegui_idle;
    }
    //tutti gli altri thread sono thread che simulano un lavoro
    else {
        return thread_lavoratore;
    }
}

static processo_t processi_oggetto[MAX_PROCESSI];
static thread_t   threads[MAX_PROCESSI][MAX_THREADS_PER_PROC];

#if !SLAB_BUF_ABILITATO
static uint8_t    stacks [MAX_PROCESSI][MAX_THREADS_PER_PROC][DIM_STACK] __attribute__((aligned(2)));
#endif

static sem_t sem_demo;      //sem per scheduler preemptive, gestisce i th //rimuovere da config.h

//stato del sistema
static uint8_t tick_sistema = 0;

// ID per esempio di comunicazione tramite mailbox
#if MAILBOX_ABILITATA
static int id_mailbox = -1;
#endif
static int pid_figlio = -1;


//  questa sezione e' relativa al kernel 2.1    //          .old

// mostro il funzionamento del micro kernel
static processo_t processo_statico;
static thread_t thread_statico;
static uint8_t stack_statico[DIM_STACK] __attribute__((aligned(2)));
static sem_t sem_statico;

//thread demo per il processo statico
void funzione_thread_statico(void) {
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[STATICO] Thread avviato"));
    #else
    send_printf("\r\n[STATICO] Thread avviato");
    #endif
    
#if MAILBOX_ABILITATA
    int id_mia_mailbox = crea_mailbox_sistema();
    if (id_mia_mailbox < 0) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STATICO] Impossibile creare mailbox: "));
        send_char('0' + ottieni_errno_sistema());
        #else
        send_printf("\r\n[STATICO] Impossibile creare mailbox: %d", ottieni_errno_sistema());
        #endif
    } else {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STATICO] Creata mailbox MID="));
        send_char('0' + id_mia_mailbox);
        #else
        send_printf("\r\n[STATICO] Creata mailbox MID=%d", id_mia_mailbox);
        #endif
    }
#endif
    
    uint8_t contatore = 0;
    
    while (1) {
        contatore++;
        
        // demo di sem_post da processo statico al main
        if ((contatore % 10) == 0) {
            signal_sem(&sem_demo);
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[STATICO] Segnalato main"));
            #else
            send_printf("\r\n[STATICO] Segnalato main");
            #endif
        }
        
#if MAILBOX_ABILITATA
        // demo di ricezione messaggi nella mailbox statica
        if (id_mia_mailbox >= 0) {
            messaggio_t msg;
            if (syscall(SYS_RICEVI_MESSAGGIO, &msg) == 0) {
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[STATICO] Messaggio da P"));
                send_char('0' + msg.pid_mittente);
                send_string_P(P(" dati="));
                send_char('0' + msg.dati[0]);
                #else
                send_printf("\r\n[STATICO] Messaggio da P%d dati=%d", msg.pid_mittente, msg.dati[0]);
                #endif
                
                // Risposta al mittente
                msg.pid_mittente = msg.pid_mittente; // Risposta al mittente
                msg.dati[0] = contatore;
                syscall(SYS_INVIA_MESSAGGIO, &msg);
            }
        }
#endif
        
    // fine kernel demo v 2.1   //

        //passaggio a scheduler preemptive    
        _delay_ms(30);
    }
}


void thread_principale(void) {
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[OS] Main in esecuzione"));
    #else
    send_printf("\r\n[OS] Main in esecuzione");
    #endif
    
    //crea un processo statico per test indipendente da config.h
    int static_pid = crea_processo(&processo_statico, 0); //priorita max
    if (static_pid > 0) {
        int result = crea_thread(&thread_statico, funzione_thread_statico, 0, stack_statico);       //processo creato (spazio allocato), ora give th
        if (result >= 0) {
            aggiungi_thread_a_processo(&processo_statico, &thread_statico);
            
            set_th_state(&thread_statico, TH_PRONTO);
            aggiungi_a_scheduler(&thread_statico);
            
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[OS] Creato thread statico T"));
            send_char('0' + thread_statico.tid);
            #else
            send_printf("\r\n[OS] Creato thread statico T%d", thread_statico.tid);
            #endif
        }
    }
    
#if MAILBOX_ABILITATA
    id_mailbox = crea_mailbox_sistema();
    if (id_mailbox < 0) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[OS] Impossibile creare mailbox: "));
        send_char('0' + ottieni_errno_sistema());
        #else
        send_printf("\r\n[OS] Impossibile creare mailbox: %d", ottieni_errno_sistema());
        #endif
    } else {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[OS] Creata mailbox MID="));
        send_char('0' + id_mailbox);
        #else
        send_printf("\r\n[OS] Creata mailbox MID=%d", id_mailbox);
        #endif
    }
#endif
    
    pid_figlio = crea_processo_sistema(1); //creo un processo con priorita piu bassa (figlio del processo main() )
    if (pid_figlio < 0) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[OS] Impossibile creare processo figlio: "));
        send_char('0' + ottieni_errno_sistema());
        #else
        send_printf("\r\n[OS] Impossibile creare processo figlio: %d", ottieni_errno_sistema());
        #endif
    } else {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[OS] Creato processo figlio PID="));
        send_char('0' + pid_figlio);
        #else
        send_printf("\r\n[OS] Creato processo figlio PID=%d", pid_figlio);
        #endif
    }
    
    while (1) {
        tick_sistema++;
        
        if ((tick_sistema % 5) == 0) {
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[OS] Tick"));
            #else
            send_printf("\r\n[OS] Tick");
            #endif
        }
        
        // Ogni 25 tick report di profiling, indipendente da config
        #if PROFILING_ABILITATO
        if ((tick_sistema % 25) == 0) {
            genera_report_profiling();
        }
        #endif
        
        // Ogni 10 tick, attiva/disattiva il semaforo
        if ((tick_sistema % 10) == 0) {
            signal_sem(&sem_demo);
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[OS] Sem++"));
            #else
            send_printf("\r\n[OS] Sem++");
            #endif
            
#if MAILBOX_ABILITATA       //msg al figlio 
            if (pid_figlio > 0) {
                messaggio_t msg;
                
                msg.pid_mittente = pid_figlio;
                msg.dati[0] = tick_sistema;
                msg.lunghezza_dati = 1;
                
                //invia usando syscall
                if (syscall(SYS_INVIA_MESSAGGIO, &msg) < 0) {
                    #if USA_STRINGHE_PROGMEM
                    send_string_P(P("\r\n[OS] Impossibile inviare messaggio: "));
                    send_char('0' + ottieni_errno_sistema());
                    #else
                    send_printf("\r\n[OS] Impossibile inviare messaggio: %d", ottieni_errno_sistema());
                    #endif
                }
            }
            
            //invia un messaggio al thread statico se esiste ancora 
            if (static_pid > 0) {
                messaggio_t msg;
                

                msg.pid_mittente = static_pid;
                msg.dati[0] = tick_sistema;
                msg.lunghezza_dati = 1;
                
                //invia usando syscall (TODO)
                if (syscall(SYS_INVIA_MESSAGGIO, &msg) < 0) {
                    #if USA_STRINGHE_PROGMEM
                    send_string_P(P("\r\n[OS] Impossibile inviare messaggio a statico: "));
                    send_char('0' + ottieni_errno_sistema());
                    #else
                    send_printf("\r\n[OS] Impossibile inviare messaggio a statico: %d", ottieni_errno_sistema());
                    #endif
                }
            }
#endif
        }
        
#if MAILBOX_ABILITATA
        // Ogni 15 tick check msg
        if ((tick_sistema % 15) == 0) {
            messaggio_t msg;

            if (syscall(SYS_RICEVI_MESSAGGIO, &msg) == 0) {     //mette in stato di wait
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[OS] Messaggio da P"));
                send_char('0' + msg.pid_mittente);
                send_string_P(P(" dati="));
                send_char('0' + msg.dati[0]);
                #else
                send_printf("\r\n[OS] Messaggio da P%d dati=%d", msg.pid_mittente, msg.dati[0]);
                #endif
            } else if (ottieni_errno_sistema() != ETIMEDOUT) {      //se ce stato un errore durante la ricezione (simulato)
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[OS] Errore ricezione: "));
                send_char('0' + ottieni_errno_sistema());
                #else
                send_printf("\r\n[OS] Errore ricezione: %d", ottieni_errno_sistema());
                #endif
            }
        }
#endif
        //per non sovraccaricare uart
        richiedi_yield();
        _delay_ms(50);
    }
}

//worker thread prova a usare un semaforo
void thread_lavoratore(void) {
    uint8_t local_counter = 0;
#if MAILBOX_ABILITATA
    int my_mailbox_id = -1;
#endif
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[W] Pronto"));
    #else
    send_printf("\r\n[W] Pronto");
    #endif
    
#if MAILBOX_ABILITATA
    my_mailbox_id = crea_mailbox_sistema();
    if (my_mailbox_id < 0) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[W] Impossibile creare mailbox: "));
        send_char('0' + ottieni_errno_sistema());
        #else
        send_printf("\r\n[W] Impossibile creare mailbox: %d", ottieni_errno_sistema());
        #endif
    } else {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[W] Creata mailbox MID="));
        send_char('0' + my_mailbox_id);
        #else
        send_printf("\r\n[W] Creata mailbox MID=%d", my_mailbox_id);
        #endif
    }
#endif
    send_printf("\r\n[THREAD %d] Avviato (prio=%d)",thread_corrente->tid, get_th_priority(thread_corrente));

    
    while (1) {
        local_counter++;            //simulo una risorsa
 
        if ((local_counter % 3) == 0) {
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[W] Attesa"));
            #else
            send_printf("\r\n[W] Attesa");
            #endif
            
            //wiat per la risorsa con timeout
            int result = attendi_sem_tempo(&sem_demo, 8);
            
            if (result == 0) {
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[W] Ottenuto!"));
                #else
                send_printf("\r\n[W] Ottenuto!");
                #endif
                _delay_ms(20);
            } else {
                //Timeout
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[W] Timeout"));
                #else
                send_printf("\r\n[W] Timeout");
                #endif
            }
        }
        
#if MAILBOX_ABILITATA
        messaggio_t msg;
        int recv_result = syscall(SYS_RICEVI_MESSAGGIO, &msg);
        if (recv_result == 0) {
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[W] Messaggio da P"));
            send_char('0' + msg.pid_mittente);
            send_string_P(P(" dati="));
            send_char('0' + msg.dati[0]);
            #else
            send_printf("\r\n[W] Messaggio da P%d dati=%d", msg.pid_mittente, msg.dati[0]);
            #endif
            
            msg.pid_mittente = 1; //pid del processo main
            msg.dati[0] = local_counter;
            msg.lunghezza_dati = 1;
            
            if (syscall(SYS_INVIA_MESSAGGIO, &msg) < 0) {
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[W] Impossibile rispondere: "));
                send_char('0' + ottieni_errno_sistema());
                #else
                send_printf("\r\n[W] Impossibile rispondere: %d", ottieni_errno_sistema());
                #endif
            } else {
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[W] Risposto a P1"));
                #else
                send_printf("\r\n[W] Risposto a P1");
                #endif
            }
        } else if (ottieni_errno_sistema() != ETIMEDOUT) {
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[W] Errore ricezione: "));
            send_char('0' + ottieni_errno_sistema());
            #else
            send_printf("\r\n[W] Errore ricezione: %d", ottieni_errno_sistema());       // crasha casualmente
            #endif
        }
#endif
    //tempo allo scheduler di scegliere nuovo th da lanciare
        _delay_ms(30);
    }
}


// Punto di ingresso del programma
int main(void) {
    rilevamento_reset_precoce();        //in caso di crush precedente
    
    //init arduino , e seriale
    board_init();
    inizializza_uart();
    
    if (MAX_PROCESSI == 0 || MAX_THREADS_PER_PROC == 0) {
        send_printf("\r\n[ERRORE] Configurazione non valida: MAX_PROCESSI=%d, MAX_THREADS_PER_PROC= %d\n",MAX_PROCESSI, MAX_THREADS_PER_PROC);
        for(;;); // fermo il kernel
    }
    
    //init array processi e pulisci mem
    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        processi[i] = NULL;
    }
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\nMicroKernel v3.0"));
    #else
    send_printf("\r\nMicroKernel v3.0");
    #endif
    
    //in caso di controller disallineato, cerco di capire il perche;+
    #if USA_STRINGHE_PROGMEM
    if (mcusr_mirror & (1<<WDRF)) send_string_P(P("\r\n[RST:WDT]"));
    if (mcusr_mirror & (1<<BORF)) send_string_P(P("\r\n[RST:BOR]"));
    if (mcusr_mirror & (1<<EXTRF)) send_string_P(P("\r\n[RST:EXT]"));
    if (mcusr_mirror & (1<<PORF)) send_string_P(P("\r\n[RST:PWR]"));
    #else
    if (mcusr_mirror & (1<<WDRF)) send_printf("\r\n[RST:WDT]");
    if (mcusr_mirror & (1<<BORF)) send_printf("\r\n[RST:BOR]");
    if (mcusr_mirror & (1<<EXTRF)) send_printf("\r\n[RST:EXT]");
    if (mcusr_mirror & (1<<PORF)) send_printf("\r\n[RST:PWR]");
    #endif
    
    // sched
    _delay_ms(100);
    
#if SLAB_BUF_ABILITATO
    inizializza_slab();
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INIT] Allocatore slab buffer"));
    #else
    send_printf("\r\n[INIT] Allocatore slab buffer");
    #endif
#endif

#if SLAB_STACK_ABILITATO
    stack_slab_init();
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INIT] Allocatore slab stack"));
    #else
    send_printf("\r\n[INIT] Allocatore slab stack");
    #endif
#endif

    //serve commentare?

    inizializza_scheduler();
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INIT] Scheduler"));
    #else
    send_printf("\r\n[INIT] Scheduler");
    #endif
    
    inizializza_subsistema_thread();
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INIT] Sottosistema thread"));
    #else
    send_printf("\r\n[INIT] Sottosistema thread");
    #endif
    
    inizializza_idle();
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INIT] Gestione energetica"));
    #else
    send_printf("\r\n[INIT] Gestione energetica");
    #endif
    

    ////////////



    inizializza_sem(&sem_demo, 1);  //inizio a bocce ferme
    inizializza_sem(&sem_statico, 0); // init  sem statico per test demo .old
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INIT] Sem=0"));
    #else
    send_printf("\r\n[INIT] Sem=0");
    #endif
    

    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INIT] Creazione processi e thread: "));
    #else
    send_printf("\r\n[INIT] Creazione processi e thread : ");
    #endif
    
    thread_t *first_thread = NULL;
    
    //todo , aggiustare dinamicamente tipo p 
    for (uint8_t p = 0; p < MAX_PROCESSI; p++) {
        
        uint8_t p_prio = byte_casuale() % (MAX_PRIORITA + 1);
        int pid = crea_processo(&processi_oggetto[p], p_prio);
        if (pid < 0) {
            
            #if PROCESS_DEBUG
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[PROC] Impossibile creare processo"));
            #else
            send_printf("\r\n[PROC] Impossibile creare processo");
            #endif
            #endif
            continue;
        }
        
        //popolo l array con i puntatori delle zone che rappresentano il processo
        processi[pid-1] = &processi_oggetto[p];

        #if PROCESS_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[PROC] Creato P"));
        send_char('0' + pid);
        send_string_P(P(" (prio "));
        send_char('0' + p_prio);
        send_string_P(P(")"));
        #else
        send_printf("\r\n[PROC] Creato P%d (prio %d)", pid, p_prio);
        #endif
        #endif
        
        //creo i thread relativi al proc
        for (uint8_t t = 0; t < MAX_THREADS_PER_PROC; t++) {
            void (*entry_fn)(void) = scegli_fn_ingresso(p, t);
            
#if SLAB_BUF_ABILITATO
            //crea thread con buffer alloacato dallo slab
            int result = crea_thread(&threads[p][t], entry_fn, 0xFF, NULL);
#else
            // thread con static stack
            int result = crea_thread(&threads[p][t], entry_fn, 0xFF, stacks[p][t]);
#endif
            
            if (result < 0) {
                #if THREAD_DEBUG
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[THR] Impossibile creare thread"));
                #else
                send_printf("\r\n[THR] Impossibile creare thread");
                #endif
                #endif
                continue;
            }
            aggiungi_thread_a_processo(&processi_oggetto[p], &threads[p][t]);
            set_th_state(&threads[p][t], TH_PRONTO);
            aggiungi_a_scheduler(&threads[p][t]);
            
            if (p == 0 && t == 0) {
                first_thread = &threads[p][t];      //salvo dove si trova il main thread
            }
            if (p == MAX_PROCESSI - 1 && t == MAX_THREADS_PER_PROC - 1) {
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[INIT] Thread idle: T"));
                send_char('0' + threads[p][t].tid);
                #else
                send_printf("\r\n[INIT] Thread idle: T%d", threads[p][t].tid);
                #endif
            }
        }
    }
    

    if (!first_thread) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[ERRORE] Nessun thread iniziale disponibile!"));
        #else
        send_printf("\r\n[ERRORE] Nessun thread iniziale disponibile!");
        #endif

        for (;;) {          //il thread main aspetta finche non ce un thread a cui dare il controllo 
            _delay_ms(100);
        }
    }
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INIT] Verifica stack thread..."));
    #else
    send_printf("\r\n[INIT] Verifica stack thread...");
    #endif


    //todo , aggiustare uint16 ,check stack
    for (uint8_t i = 0; i < MAX_THREADS_GLOBAL; i++) {
        thread_t *t = pool_threads[i];
        if (t) {
            uintptr_t base_stack = (uintptr_t)t->base_stack;
            uintptr_t cima_stack = base_stack + DIM_STACK - 1;
            //intptr_t fondo_sicuro = base_stack - DIM_STACK_FRAME;
            
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[VERIFICA] T"));
            send_char('0' + t->tid);
            send_string_P(P(" stack@0x"));
            char hex[5];
            snprintf(hex, sizeof(hex), "%04x", (uint16_t)base_stack);
            send_string(hex);
            send_string_P(P("-0x"));
            snprintf(hex, sizeof(hex), "%04x", (uint16_t)cima_stack);
            send_string(hex);
            send_string_P(P(" SP=0x"));
            snprintf(hex, sizeof(hex), "%04x", (uint16_t)t->puntatore_stack);
            send_string(hex);
            #else
            send_printf("\r\n[VERIFICA] T%d stack@0x%04x-0x%04x SP=0x%04x", 
                    t->tid, 
                    (uint16_t)base_stack, 
                    (uint16_t)cima_stack,
                    (uint16_t)t->puntatore_stack);
            #endif
        }
    }
    
#if SLAB_BUF_ABILITATO && STACK_DEBUG
    stampa_statistiche_slab();
#endif
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[AVVIO] Kernel con T"));
    send_char('0' + first_thread->tid);
    #else
    send_printf("\r\n[AVVIO] Kernel con T%d", first_thread->tid);
    #endif
    _delay_ms(100);

    //avvio primo thread simulato (main, idle non sono contano)    
    avvia_scheduler(first_thread);
    
    for (;;) {      //qui non dovrebbe mai arrivarci
        _delay_ms(100);
    }
    
    return -1;      //firmware fallito,corruzione non gestita,o mem leak
}
