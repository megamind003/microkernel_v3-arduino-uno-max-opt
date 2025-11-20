#include "process.h"
#include "thread.h"
#include "scheduler.h"
#include "uart.h"
#include "config.h"
#include <stdlib.h>

static uint8_t pid_liberi = (1 << MAX_PROCESSI) - 1;  // bit i=1 se pid i libero
processo_t *processi[MAX_PROCESSI];

//seme per la generazione di numeri casuali
static uint16_t seme_rand_proc = 0xABCD;

//shift register 
static uint8_t byte_casuale_proc(void) {
    uint8_t lsb = seme_rand_proc & 1;
    seme_rand_proc >>= 1;       //genero rng
    if (lsb) {
        seme_rand_proc ^= 0xB400; // Polinomio x^16 + x^14 + x^13 + x^11 + 1
    }
    return (uint8_t)(seme_rand_proc & 0xFF);
}

static int alloca_pid(void) {
    if (pid_liberi == 0){
        #if DEBUG_ABILITATO
        send_printf("\r\n[PROC] PID liberi: 0x%x (MAX_PROCESSI=%d)", 
                   pid_liberi, MAX_PROCESSI);
        #endif
        return -1;
    }
    for (int i = 0; i < MAX_PROCESSI; i++) {
        if (pid_liberi & (1 << i)) {
            pid_liberi &= ~(1 << i);
            return i + 1; //pid 0 -> main , pid proc -1 -> idle
        }
    }
    return -1;
}

static void libera_pid(int pid) {
    if (pid > 0 && pid <= MAX_PROCESSI) {
        pid_liberi |= (1 << (pid - 1));
        processi[pid - 1] = NULL;
    }
}

static uint8_t genera_priorita_casuale(void) {
    return byte_casuale_proc() % (MAX_PRIORITA + 1);
}

int crea_processo(processo_t *p, uint8_t priorita) {
    int pid = alloca_pid();
    if (pid < 0) {
        #if PROCESSO_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[PROC] Nessun PID disponibile"));
        #else
        send_printf("\r[PROC] Nessun PID disponibile");
        #endif
        #endif
        //#for(::){}
        return -1;
    }
    
    //se priorità = 0xFF, genera una priorita casuale
    if (priorita == 0xFF) {
        priorita = genera_priorita_casuale();
    }
    
    p->pid = pid;
    p->priorita = priorita;
    p->stato = PROC_PRONTO;
    p->num_threads = 0;
    
    //inizializza array dei thread
    for (uint8_t i = 0; i < MAX_THREADS_PER_PROC; i++) {
        p->threads[i] = NULL;
    }
    
    //registra il processo nell array globale
    processi[pid - 1] = p;
    
    #if PROCESSO_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[PROC] Creato PID="));
    send_char('0' + pid);
    send_string_P(P(" prio="));
    send_char('0' + priorita);
    #else
    send_printf("\r[PROC] Creato PID=%d prio=%d", pid, priorita);
    #endif
    #endif
    
    return p->pid;
}

int aggiungi_thread_a_processo(processo_t *p, thread_t *t) {
    if (!p || !t) {
        #if PROCESSO_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[PROC] Puntatore a processo o thread non valido"));
        #else
        send_printf("\r[PROC] Puntatore a processo o thread non valido");
        #endif
        #endif
        return -1;
    }
    
    if (p->num_threads >= MAX_THREADS_PER_PROC) {
        #if PROCESSO_DEBUG
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[PROC] P"));
        send_char('0' + p->pid);
        send_string_P(P(": Limite thread raggiunto"));
        #else
        send_printf("\r[PROC] P%d: Limite thread raggiunto", p->pid);
        #endif
        #endif
        return -1;
    }
    
    if (get_th_priority(t) == 0xFF) {
        set_th_priority(t, p->priorita);
    }
    
    p->threads[p->num_threads++] = t;
    
    #if PROCESSO_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[PROC] P"));
    send_char('0' + p->pid);
    send_string_P(P(": Aggiunto T"));
    send_char('0' + t->tid);
    #else
    send_printf("\r[PROC] P%d: Aggiunto T%d (%d/%d threads)", 
               p->pid, t->tid, p->num_threads, MAX_THREADS_PER_PROC);
    #endif
    #endif
    
    return 0;
}

void termina_processo(processo_t *p) {
    if (!p) return;
    
    #if PROCESSO_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[PROC] Terminazione P"));
    send_char('0' + p->pid);
    #else
    send_printf("\r[PROC] Terminazione P%d con %d thread", p->pid, p->num_threads);
    #endif
    #endif
    
    for (uint8_t i = 0; i < p->num_threads; i++) {
        thread_t *t = p->threads[i];
        if (t && get_th_state(t) != TH_TERMINATO) {     // mette th in stato termino, e modifica mask
            ready_mask &= ~(1 << t->tid);
            set_th_state(t, TH_TERMINATO);
            
            #if PROCESSO_DEBUG
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[PROC] P"));
            send_char('0' + p->pid);
            send_string_P(P(": Terminato T"));
            send_char('0' + t->tid);
            #else
            send_printf("\r[PROC] P%d: Terminato T%d", p->pid, t->tid);
            #endif
            #endif
        }
    }
    
    p->stato = PROC_TERMINATO;
    libera_pid(p->pid);
}

//get puntatore a un processo dato il PID
processo_t *ottieni_processo_da_pid(uint8_t pid) {
    if (pid == 0 || pid > MAX_PROCESSI) return NULL;
    return processi[pid - 1];
}

uint8_t conta_processi_attivi(void) {
    uint8_t contatore = 0;
    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        if (processi[i] && processi[i]->stato != PROC_TERMINATO) {
            contatore++;
        }
    }
    return contatore;
}
