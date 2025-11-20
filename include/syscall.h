#pragma once
#include <stdint.h>
#include "thread.h"
#include "process.h"
#include "config.h"

//codici delle syscall
typedef enum {
    SYS_CREA_PROCESSO = 0,
    SYS_TERMINA_PROCESSO,
#if MAILBOX_ABILITATA       //check main
    SYS_INVIA_MESSAGGIO,
    SYS_RICEVI_MESSAGGIO,
    SYS_CREA_MAILBOX,
    SYS_DISTRUGGI_MAILBOX
#endif
} codice_syscall_t;     //__packed ?

#if MAILBOX_ABILITATA
typedef struct {
    uint8_t pid_mittente;
    uint8_t dati[8];        //msg
    uint8_t lunghezza_dati; // Lunghezza dati => meno overhead
} __attribute__((packed)) messaggio_t;

typedef struct mailbox_t mailbox_t;
#endif

int syscall(codice_syscall_t codice, void *arg);
int ottieni_errno_sistema(void);        //futuro coredump?


//wrapper syscall
int crea_processo_sistema(uint8_t priorita);
int termina_processo_sistema(uint8_t pid);

#if MAILBOX_ABILITATA
int crea_mailbox_sistema(void);
int distruggi_mailbox_sistema(int id_mailbox);
int invia_messaggio_sistema(uint8_t pid_dest, messaggio_t *msg);
int ricevi_messaggio_sistema(messaggio_t *msg, uint16_t timeout);
#endif


void inizializza_syscall(void); 