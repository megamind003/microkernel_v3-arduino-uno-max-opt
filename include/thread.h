#pragma once
#include <stdint.h>
#include <stdbool.h>
#include "config.h"


typedef enum { 
    TH_PRONTO,
    TH_IN_ESECUZIONE, 
    TH_BLOCCATO,
    TH_TERMINATO
} stato_thread_t;

#if OTTIMIZZA_DIM_TCB
typedef struct thread_t {
    uint16_t sp_salvato;
    uint16_t pc_thread;//prog count entry point del th
    void (*funzione)(void);
    uint8_t *puntatore_stack ; //* stack_corrente (ripristinare dopo context)
    uint8_t *base_stack;// base stack per check corruption
    uint8_t tid;            //identificatore [0..MAX_THREADS-1]
    uint8_t flags;          //flag combinati: 2 bit inferiori = stato, 2 bit successivi = priorita
                            //bit 0-1: stato (0-3)
                            //bit 2-3: priorità (0-3)
                            //sto cercando di fare entrare TUTTO
    uint8_t avviato;//  0/1
    uint16_t timeout; //timeout per operazioni bloccanti (in tick)
} __attribute__((packed)) thread_t;




#define get_th_state(t) ((stato_thread_t)((t)->flags & 0x03))
#define set_th_state(t, s) (t)->flags = ((t)->flags & ~0x03) | ((s) & 0x03)

#define get_th_priority(t) (((t)->flags >> 2) & 0x03) //.old
#define set_th_priority(t, p) (t)->flags = ((t)->flags & ~0x0C) | (((p) & 0x03) << 2)


#else
typedef struct thread_t {       
    uint16_t sp_salvato;      
    uint16_t pc_thread;     
    uint16_t timeout;       
    uint32_t tempo_esecuzione;       
    
    
    void (*funzione)(void);       
    uint8_t *puntatore_stack;     
    uint8_t *base_stack;    
    
    
    stato_thread_t stato;   
    uint8_t priorita;       
    uint8_t tid;            
    uint8_t avviato;    
} __attribute__((packed)) thread_t;

#define ottieni_stato_thread(t) ((t)->stato)
#define imposta_stato_thread(t, s) (t)->stato = (s)

#define ottieni_priorita_thread(t) ((t)->priorita)
#define imposta_priorita_thread(t, p) (t)->priorita = (p)

#endif

//array globale dei thread (mask)
extern thread_t *pool_threads[MAX_THREADS_GLOBAL];
extern thread_bitmap_t tid_liberi;

void inizializza_sottosistema_thread(void);

int crea_thread(thread_t *t, void (*fn)(void), uint8_t priorita, uint8_t *memoria_stack);

void termina_thread(void);

extern void thread_wrapper(void);

//JMP_BUF data //context switch v1 no asm
//ottieni il program counter e lo stack pointer dal buffer 
#define JMP_BUF_GET_PC(b) ((uint16_t)(((uint8_t*)(b))[0] | ((uint16_t)((uint8_t*)(b))[1] << 8)))

#define JMP_BUF_GET_SP(b) ((uint16_t)(((uint8_t*)(b))[22] | ((uint16_t)((uint8_t*)(b))[21] << 8)))