#include "stack_slab.h"
#include "uart.h"
#include <avr/interrupt.h>
#include <string.h>
#include <stdlib.h>

#if SLAB_STACK_ABILITATO

static uint8_t buffer_stack_slab[NUM_POOL_SLAB_STACK][DIM_SLOT_SLAB_STACK] __attribute__((aligned(2)));
static thread_bitmap_t bitmap_liberi_stack_slab = THREAD_BITMAP_ALL;        //guarda stack_monitor
static uint8_t contatore_allocati_stack_slab = 0;







static void verifica_dim_pool_stack(void) {
    if (NUM_POOL_SLAB_STACK < MAX_THREADS_GLOBAL) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STACK_SLAB] ERRORE CRITICO: NUM_POOL_SLAB_STACK < MAX_THREADS_GLOBAL!"));
        send_string_P(P("\r\n  Dimensione pool = "));
        char buf[4];
        itoa(NUM_POOL_SLAB_STACK, buf, 10);
        send_string(buf);
        send_string_P(P(", MAX_THREADS_GLOBAL = "));
        itoa(MAX_THREADS_GLOBAL, buf, 10);
        send_string(buf);
        send_string_P(P("\r\n  L'allocazione dello stack fallirà dopo "));
        itoa(NUM_POOL_SLAB_STACK, buf, 10);
        send_string(buf);
        send_string_P(P(" thread!"));
        #else
        send_printf("\r\n[STACK_SLAB] ERRORE CRITICO: NUM_POOL_SLAB_STACK < MAX_THREADS_GLOBAL!");
        send_printf("\r\n  Dimensione pool = %d, MAX_THREADS_GLOBAL = %d", 
                   NUM_POOL_SLAB_STACK, MAX_THREADS_GLOBAL);
        send_printf("\r\n  L'allocazione dello stack fallirà dopo %d thread!", NUM_POOL_SLAB_STACK);
        #endif
    }
}

void stack_slab_init(void) {
    bitmap_liberi_stack_slab = THREAD_BITMAP_ALL;           //da RIVEDERE [CRITICO]
    contatore_allocati_stack_slab = 0;
    
    memset(buffer_stack_slab, 0, sizeof(buffer_stack_slab));        //pulisco riavvio   // todo => funzione generale che pulisce tutto, molto overhead per ogni inizializzazione    
    verifica_dim_pool_stack();
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[STACK_SLAB] Inizializzati "));
    char buf[4];
    itoa(NUM_POOL_SLAB_STACK, buf, 10);
    send_string(buf);
    send_string_P(P(" stack di "));
    itoa(DIM_SLOT_SLAB_STACK, buf, 10);
    send_string(buf);
    send_string_P(P(" byte"));
    
    send_string_P(P("\r\n[STACK_SLAB] Bitmap liberi: 0x"));
    char hex_buf[5];



    #if MAX_THREADS_GLOBAL <= 8                     //da rivedere 
    itoa(bitmap_liberi_stack_slab, hex_buf, 16);
    #else
    itoa((uint16_t)bitmap_liberi_stack_slab, hex_buf, 16);
    #endif
    send_string(hex_buf);
    #else
    send_printf("\r\n[STACK_SLAB] Inizializzati %d stack di %d byte", NUM_POOL_SLAB_STACK, DIM_SLOT_SLAB_STACK);
    #endif
    
    if (NUM_POOL_SLAB_STACK < MAX_THREADS_GLOBAL) {         //serve spiegarlo??
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STACK_SLAB] ATTENZIONE: Stack pool count < MAX_THREADS_GLOBAL!"));
        send_string_P(P("\r\n  Pool="));
        itoa(NUM_POOL_SLAB_STACK, buf, 10);
        send_string(buf);
        send_string_P(P(" MaxThreads="));
        itoa(MAX_THREADS_GLOBAL, buf, 10);
        send_string(buf);
        #else
        send_printf("\r\n[STACK_SLAB] ATTENZIONE: Stack pool count < MAX_THREADS_GLOBAL!");
        send_printf("\r\n  Pool=%d MaxThreads=%d", NUM_POOL_SLAB_STACK, MAX_THREADS_GLOBAL);
        #endif
    }
    
    if (DIM_STACK_FRAME >= DIM_STACK) {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STACK_SLAB] ERRORE CRITICO: DIM_STACK_FRAME >= DIM_STACK!"));
        send_string_P(P("\r\n  DIM_STACK_FRAME="));
        char buf[4];
        itoa(DIM_STACK_FRAME, buf, 10);
        send_string(buf);
        send_string_P(P(", DIM_STACK="));
        itoa(DIM_STACK, buf, 10);
        send_string(buf);
        #else
        send_printf("\r\n[STACK_SLAB] ERRORE CRITICO: DIM_STACK_FRAME >= DIM_STACK!");
        send_printf("\r\n  DIM_STACK_FRAME=%d, DIM_STACK=%d", 
                   DIM_STACK_FRAME, DIM_STACK);
        #endif
    }
}

uint8_t* alloca_stack_slab(void) {
    //verifica se allocato troppi stack (overflow)
    if (contatore_allocati_stack_slab >= NUM_POOL_SLAB_STACK){
        #if DEBUG_ABILITATO
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STACK_SLAB] Errore: Numero massimo di stack raggiunto ("));
        char buf[4];
        itoa(NUM_POOL_SLAB_STACK, buf, 10);
        send_string(buf);
        send_string_P(P(" stack)"));
        #else
        send_printf("\r\n[STACK_SLAB] Errore: Numero massimo di stack raggiunto (%d stack)", NUM_POOL_SLAB_STACK);
        #endif
        #endif
        return NULL;
    }
    cli();
    
    for (uint8_t i = 0; i < NUM_POOL_SLAB_STACK; i++) {         //mi scorro la bitmap per trovare un posto 
        if (bitmap_liberi_stack_slab & ((thread_bitmap_t)1 << i)) {
            bitmap_liberi_stack_slab &= ~((thread_bitmap_t)1 << i);
            contatore_allocati_stack_slab++;
            
            memset(buffer_stack_slab[i], 0, DIM_SLOT_SLAB_STACK);           //per sicurezza, se uso precedente lo aveva sporcato
            uint8_t* stack_allocato = buffer_stack_slab[i];
            
            if ((uintptr_t)stack_allocato & 0x01) {         //verifico allineamento per fast operation
                #if DEBUG_ABILITATO
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[STACK_SLAB] ATTENZIONE: Stack non allineato a parola!"));
                #else
                send_printf("\r\n[STACK_SLAB] ATTENZIONE: Stack non allineato a parola!");
                #endif
                #endif
            }
            sei();
            //sei()         // esco dal critico
            
            #if DEBUG_ABILITATO && THREAD_DEBUG
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[STACK_SLAB] Allocato stack #"));
            send_char('0' + i);
            send_string_P(P(" @0x"));
            char hex[5];
            itoa((uint16_t)stack_allocato, hex, 16);
            send_string(hex);



            send_string_P(P(" ("));
            char buf[4];
            itoa(NUM_POOL_SLAB_STACK - contatore_allocati_stack_slab, buf, 10);
            send_string(buf);
            send_string_P(P(" rimanenti)"));
            #else
            send_printf("\r\n[STACK_SLAB] Allocato stack #%d @0x%04x (%d rimanenti)", 
                      i, (uint16_t)stack_allocato, NUM_POOL_SLAB_STACK - contatore_allocati_stack_slab);
            #endif
            #endif
            
            return stack_allocato;
        }
    }
    

    // se arrivo qua non ci sono abbastanza buffer
    sei();
    #if DEBUG_ABILITATO
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[STACK_SLAB] Errore: Nessuno stack disponibile (bitmap=0x"));
    char hex_buf[5];
    #if MAX_THREADS_GLOBAL <= 8
    itoa(bitmap_liberi_stack_slab, hex_buf, 16);
    #else
    itoa((uint16_t)bitmap_liberi_stack_slab, hex_buf, 16);
    #endif
    send_string(hex_buf);
    send_string_P(P(")"));
    #else
    send_printf("\r\n[STACK_SLAB] Errore: Nessuno stack disponibile (bitmap=0x%x)",     (uint16_t)bitmap_liberi_stack_slab);
    #endif
    #endif
    return NULL;
}

static uint8_t puntatore_stack_valido(uint8_t* ptr) {
    uintptr_t addr = (uintptr_t)ptr;
    uintptr_t inizio_pool = (uintptr_t)buffer_stack_slab;
    uintptr_t fine_pool = inizio_pool + sizeof(buffer_stack_slab);    
    if (addr >= inizio_pool && addr < fine_pool) {
        uintptr_t offset = addr - inizio_pool;
        return (offset % DIM_SLOT_SLAB_STACK) == 0;
    }
    
    return 0;
}


// riprendo le funzioni di slab_v2.c

void libera_stack_slab(uint8_t* stack) {
    if (!stack) return;    
    cli();
    
    if (!puntatore_stack_valido(stack)) {
        #if DEBUG_ABILITATO
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STACK_SLAB] Errore: puntatore stack non valido 0x"));
        char hex_buf[5];
        itoa((uint16_t)stack, hex_buf, 16);
        send_string(hex_buf);
        #else
        send_printf("\r\n[STACK_SLAB] Errore: puntatore stack non valido 0x%04x", (uint16_t)stack);
        #endif
        #endif
        sei();
        return;
    }
    
    uint8_t indice = ((uint8_t*)stack - (uint8_t*)buffer_stack_slab) / DIM_SLOT_SLAB_STACK;     //check correttezza ptr
    if (indice >= NUM_POOL_SLAB_STACK) {
        #if DEBUG_ABILITATO
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STACK_SLAB] Errore: indice stack non valido "));
        char buf[4];
        itoa(indice, buf, 10);
        send_string(buf);
        send_string_P(P(" >= "));
        itoa(NUM_POOL_SLAB_STACK, buf, 10);
        send_string(buf);
        #else
        send_printf("\r\n[STACK_SLAB] Errore: indice stack non valido %d >= %d", indice, NUM_POOL_SLAB_STACK);
        #endif
        #endif
        sei();
        return;
    }
    

    //stack free ?
    if (bitmap_liberi_stack_slab & ((thread_bitmap_t)1 << indice)) {
        #if DEBUG_ABILITATO
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[STACK_SLAB] Attenzione: doppia liberazione sullo stack #"));
        char buf[4];
        itoa(indice, buf, 10);
        send_string(buf);
        #else
        send_printf("\r\n[STACK_SLAB] Attenzione: doppia liberazione sullo stack #%d", indice);
        #endif
        #endif




        sei();
        return;
    }
    
    memset(stack, 0, DIM_SLOT_SLAB_STACK);      //potrei sembrare paranoico, ma mi hanno causato piu di qualche problema con asan , se non puliti :)

    bitmap_liberi_stack_slab |= ((thread_bitmap_t)1 << indice);     //ovviamente ora che e' libero , lo segno come tale per gli altri
    
    if (contatore_allocati_stack_slab > 0) {
        contatore_allocati_stack_slab--;
    }
    
    #if DEBUG_ABILITATO && THREAD_DEBUG
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[STACK_SLAB] Liberato stack #"));
    send_char('0' + indice);
    send_string_P(P(" ("));
    char buf[4];
    itoa(contatore_allocati_stack_slab, buf, 10);
    send_string(buf);
    send_string_P(P("/"));
    itoa(NUM_POOL_SLAB_STACK, buf, 10);
    send_string(buf);
    send_string_P(P(" in uso)"));
    #else
    send_printf("\r\n[STACK_SLAB] Liberato stack #%d (%d/%d in uso)", indice, contatore_allocati_stack_slab, NUM_POOL_SLAB_STACK);
    #endif
    #endif
    

    sei();
    //return 0;
}

static uint8_t conta_stack_liberi(void) {
    uint8_t contatore = 0;    
    thread_bitmap_t bitmap = bitmap_liberi_stack_slab;
    for (uint8_t i = 0; i < NUM_POOL_SLAB_STACK; i++) {
        if (bitmap & 1) contatore++;
        bitmap >>= 1;
    }
    
    return contatore;
}

void stampa_statistiche_slab_stack(void) {
    uint8_t conteggio_liberi = conta_stack_liberi();
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[STACK_SLAB] Statistiche: "));
    char buf[4];
    itoa(conteggio_liberi, buf, 10);
    send_string(buf);
    send_string_P(P("/"));
    itoa(NUM_POOL_SLAB_STACK, buf, 10);
    send_string(buf);
    send_string_P(P(" liberi ("));
    itoa(DIM_SLOT_SLAB_STACK, buf, 10);
    send_string(buf);
    send_string_P(P(" byte ciascuno)"));
    
    send_string_P(P("\r\n[STACK_SLAB] Bitmap corrente: 0x"));
    char hex_buf[5];
    #if MAX_THREADS_GLOBAL <= 8
    itoa(bitmap_liberi_stack_slab, hex_buf, 16);
    #else
    itoa((uint16_t)bitmap_liberi_stack_slab, hex_buf, 16);
    #endif
    send_string(hex_buf);
    #else
    send_printf("\r\n[STACK_SLAB] Statistiche: %d/%d liberi (%d byte ciascuno)", 
                conteggio_liberi, NUM_POOL_SLAB_STACK, DIM_SLOT_SLAB_STACK);
    #endif
}

#endif