#include "syscall.h"
#include "process.h"
#include "thread.h"
#include "semaphore.h"
#include "uart.h"
#include "config.h"



#include <avr/interrupt.h>
#include <string.h>
#include <stdlib.h>
#include <errno.h>



//get err
static int errno_sistema = 0;
int ottieni_errno_sistema(void) {
    return errno_sistema;
}


#if MAILBOX_ABILITATA
struct mailbox_t {
    sem_t sem;
    uint8_t pid_proprietario;
    uint8_t in_uso; //per flag
    messaggio_t messaggio;
} __attribute__((packed));

static mailbox_t mailbox[MAX_PROCESSI];
#endif



void inizializza_syscall(void) {
    errno_sistema = 0;          // se != 0  , errore _> enum?

    
#if MAILBOX_ABILITATA
    for (uint8_t i = 0; i < MAX_PROCESSI; i++){
        mailbox[i].in_uso = 0;
        inizializza_sem(&mailbox[i].sem, 0);
    }
#endif
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SYS] Inizializzato"));
    #else
    send_printf("\r\n[SYS] Inizializzato");
    #endif
}


int syscall(codice_syscall_t codice, void *arg){
    int risultato = -1;
    errno_sistema = 0;
    cli();
    
    switch (codice) {           //vado ad accettare solo poche sys call per la demo
        case SYS_CREA_PROCESSO:{
            uint8_t priorita = (uint8_t)(uintptr_t)arg;
            risultato = crea_processo_sistema(priorita);
            break;
        }
        case SYS_TERMINA_PROCESSO:{
            uint8_t pid = (uint8_t)(uintptr_t)arg;
            risultato = termina_processo_sistema(pid);
            break;
        }
        
#if MAILBOX_ABILITATA
        case SYS_CREA_MAILBOX: {
            risultato = crea_mailbox_sistema();
            break;
        }
        
        case SYS_DISTRUGGI_MAILBOX: {
            int id_mailbox = (int)(intptr_t)arg;
            risultato = distruggi_mailbox_sistema(id_mailbox);
            break;
        }
        
        case SYS_INVIA_MESSAGGIO: {
            messaggio_t *msg = (messaggio_t*)arg;
            if (msg) {
                uint8_t pid_dest = msg->pid_mittente;//dest e già in pid_mittente
                risultato = invia_messaggio_sistema(pid_dest, msg);
            } else {
                errno_sistema = EINVAL;
            }
            break;
        }
        
        case SYS_RICEVI_MESSAGGIO: {
            messaggio_t *msg = (messaggio_t*)arg;
            if (msg) {
                risultato = ricevi_messaggio_sistema(msg, 0);//no timeout (problemi di sync)
            } else {
                errno_sistema = EINVAL;
            }
            break;
        }
#endif
        
        default:            //se qualcuno prova a lanciare una call non registrata
            errno_sistema = EINVAL;
            risultato = -1;
            break;
    }
    
    sei();
    return risultato;
}

//#define error_handler()

int crea_processo_sistema(uint8_t priorita) {
    processo_t *nuovo_processo = (processo_t*)malloc(sizeof(processo_t));
    if (!nuovo_processo) {
        errno_sistema = ENOMEM;
        return -1;
    }
    memset(nuovo_processo, 0, sizeof(processo_t));      //ordinaria pulizia
    
    int pid = crea_processo(nuovo_processo, priorita);
    if (pid < 0) {
        free(nuovo_processo);
        errno_sistema = ENOSPC;
        return -1;
    }
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SYS] Creato processo PID="));
    send_char('0' + pid);
    #else
    send_printf("\r\n[SYS] Creato processo PID=%d", pid);
    #endif
    
    return pid;
}

int termina_processo_sistema(uint8_t pid) {
    processo_t *p = ottieni_processo_da_pid(pid);
    if (!p) {
        errno_sistema = ESRCH;
        return -1;
    }
    
    termina_processo(p);
    free(p);
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SYS] Terminato processo PID="));
    send_char('0' + pid);
    #else
    send_printf("\r\n[SYS] Terminato processo PID=%d", pid);
    #endif
    
    return 0;
}

#if MAILBOX_ABILITATA           //per risparmiare memoria (rom), faccio il check sia sopra che qui
int crea_mailbox_sistema(void) {
    extern thread_t *thread_corrente;
    processo_t *processo_corrente = NULL;
    
    // Trova il processo corrente
    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        if (processi[i]) {
            for (uint8_t j = 0; j < processi[i]->num_threads; j++) {
                if (processi[i]->threads[j] == thread_corrente) {
                    processo_corrente = processi[i];
                    break;
                }
            }
            if (processo_corrente) break;
        }
    }
    
    if (!processo_corrente) {
        errno_sistema = ESRCH; 
        return -1;
    }
    
    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        if (!mailbox[i].in_uso) {
            mailbox[i].in_uso = 1;
            mailbox[i].pid_proprietario = processo_corrente->pid;
            inizializza_sem(&mailbox[i].sem, 0); 
            
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[SYS] Creata mailbox MID="));
            send_char('0' + i);
            #else
            send_printf("\r\n[SYS] Creata mailbox MID=%d", i);
            #endif
            
            return i; //id della mailbox
        }
    }
    errno_sistema = ENOMEM; 
    return -1;
}

int distruggi_mailbox_sistema(int id_mailbox){
    if (id_mailbox < 0 || id_mailbox >= MAX_PROCESSI) {
        errno_sistema = EINVAL;
        return -1;
    }
    
    extern thread_t *thread_corrente;
    processo_t *processo_corrente = NULL;

    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        if (processi[i]) {
            for (uint8_t j = 0; j < processi[i]->num_threads; j++) {
                if (processi[i]->threads[j] == thread_corrente) {
                    processo_corrente = processi[i];
                    break;
                }
            }
            if (processo_corrente) break;
        }
    }
    
    if (!processo_corrente) {
        errno_sistema = ESRCH; 
        return -1;
    }
    
    
    if (!mailbox[id_mailbox].in_uso) {
        errno_sistema = EINVAL; 
        return -1;
    }
    
    if (mailbox[id_mailbox].pid_proprietario != processo_corrente->pid) {
        errno_sistema = EPERM; 
        return -1;
    }
    
    
    mailbox[id_mailbox].in_uso = 0;
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SYS] Distrutta mailbox MID="));
    send_char('0' + id_mailbox);
    #else
    send_printf("\r\n[SYS] Distrutta mailbox MID=%d", id_mailbox);
    #endif
    
    return 0;
}


int invia_messaggio_sistema(uint8_t pid_dest, messaggio_t *msg) {
    if (!msg) {
        errno_sistema = EINVAL; 
        return -1;
    }
    
    extern thread_t *thread_corrente;
    processo_t *processo_corrente = NULL;
    
    
    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        if (processi[i]) {
            for (uint8_t j = 0; j < processi[i]->num_threads; j++) {
                if (processi[i]->threads[j] == thread_corrente) {
                    processo_corrente = processi[i];
                    break;
                }
            }
            if (processo_corrente) break;
        }
    }
    
    if (!processo_corrente) {
        errno_sistema = ESRCH; 
        return -1;
    }
        
    processo_t *processo_dest = ottieni_processo_da_pid(pid_dest);
    if (!processo_dest) {
        errno_sistema = ESRCH; 
        return -1;
    }
    
    
    int id_mailbox = -1;
    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        if (mailbox[i].in_uso && mailbox[i].pid_proprietario == pid_dest) {
            id_mailbox = i;
            break;
        }
    }
    
    if (id_mailbox == -1) {
        errno_sistema = ENOENT; 
        return -1;
    }
    msg->pid_mittente = processo_corrente->pid;
    memcpy(&mailbox[id_mailbox].messaggio, msg, sizeof(messaggio_t));
    signal_sem(&mailbox[id_mailbox].sem);
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SYS] Messaggio P"));
    send_char('0' + processo_corrente->pid);
    send_string_P(P("->P"));
    send_char('0' + pid_dest);
    #else
    send_printf("\r\n[SYS] Messaggio P%d->P%d", processo_corrente->pid, pid_dest);
    #endif
    
    return 0;
}


int ricevi_messaggio_sistema(messaggio_t *msg, uint16_t timeout) {
    if (!msg) {
        errno_sistema = EINVAL; 
        return -1;
    }
    
    extern thread_t *thread_corrente;
    processo_t *processo_corrente = NULL;
    
    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        if (processi[i]) {
            for (uint8_t j = 0; j < processi[i]->num_threads; j++) {            //scorro e metto il procsso corrente
                if (processi[i]->threads[j] == thread_corrente) {
                    processo_corrente = processi[i];
                    break;
                }
            }
            if (processo_corrente) break;
        }
    }
    
    if (!processo_corrente) {
        errno_sistema = ESRCH; 
        return -1;
    }
    
    int id_mailbox = -1;
    for (uint8_t i = 0; i < MAX_PROCESSI; i++) {
        if (mailbox[i].in_uso && mailbox[i].pid_proprietario == processo_corrente->pid) {
            id_mailbox = i;
            break;
        }
    }
    
    if (id_mailbox == -1) {
        errno_sistema = ENOENT; 
        return -1;
    }
    
    
    int risultato;
    if (timeout > 0) {
        risultato = attendi_sem_tempo(&mailbox[id_mailbox].sem, timeout);
    } else {
        risultato = attendi_sem(&mailbox[id_mailbox].sem);
    }
    
    if (risultato != 0) {
        errno_sistema = ETIMEDOUT; 
        return -1;
    }

    memcpy(msg, &mailbox[id_mailbox].messaggio, sizeof(messaggio_t));
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SYS] Ricevuto msg da P"));
    send_char('0' + msg->pid_mittente);
    #else
    send_printf("\r\n[SYS] Ricevuto msg da P%d", msg->pid_mittente);
    #endif
    
    return 0;
}
#endif 