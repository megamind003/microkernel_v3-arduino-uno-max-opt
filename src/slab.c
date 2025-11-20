#include "slab.h"
#include "uart.h"
#include <avr/interrupt.h>
#include <string.h>
#include <stdlib.h>

#if SLAB_BUF_ABILITATO


static uint8_t buffer_slab[SLAB_BUF_POOL_COUNT][SLAB_BUF_SLOT_SIZE] __attribute__((aligned(2)));        //facilito l accesso , dato che dovro usarlo per tenere traccia costante

//bit i=1 ==> libero        //todo dynamic
static uint8_t bitmap_liberi_slab = 0xFF;

static uint8_t contatore_allocati_slab = 0;

void inizializza_slab(void) {
    bitmap_liberi_slab = (1 << SLAB_BUF_POOL_COUNT) - 1;
    contatore_allocati_slab = 0;
    
    memset(buffer_slab, 0, sizeof(buffer_slab));            //se arduino si riavvia potrebbero essere sporchi i buffer
                                                            //lo so , aggiunge overhead, ma ho visto che e' meglio un po di calcolo in piu che stare a debuggare per due ore :) 
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SLAB] Inizializzati "));
    char buf[4];
    itoa(SLAB_BUF_POOL_COUNT, buf, 10);
    send_string(buf);
    send_string_P(P(" buffer di "));
    itoa(SLAB_BUF_SLOT_SIZE, buf, 10);
    send_string(buf);
    send_string_P(P(" byte"));
    #else
    send_printf("\r\n[SLAB] Inizializzati %d buffer di %d byte", 
                SLAB_BUF_POOL_COUNT, SLAB_BUF_SLOT_SIZE);
    #endif
}

void* alloca_slab(size_t size) {
    if (size > SLAB_BUF_SLOT_SIZE)return NULL;
    
    //entro in critico
    cli();
    
    for (uint8_t i = 0; i < SLAB_BUF_POOL_COUNT; i++) {
        if (bitmap_liberi_slab & (1 << i)){
            bitmap_liberi_slab &= ~(1 << i);
            contatore_allocati_slab++;
            sei();                  
            memset(buffer_slab[i], 0, SLAB_BUF_SLOT_SIZE);
            
            return buffer_slab[i];  //BUFFER ALLOCATO E ASSOCIATO (!= null) 
        }
    }
    
    sei();      //qui non dovrebbe arrivare 
    //se nessun buffer
    return NULL;
}

static uint8_t puntatore_slab_valido(void* ptr) {
    uintptr_t addr = (uintptr_t)ptr;            //*p = 0X...
    
    uintptr_t inizio_pool = (uintptr_t)buffer_slab;
    uintptr_t fine_pool = inizio_pool + sizeof(buffer_slab);
    
    if (addr >= inizio_pool && addr < fine_pool) {
        uintptr_t offset = addr - inizio_pool;      
        return (offset % SLAB_BUF_SLOT_SIZE) == 0;          //controlloc he l indirizzo sia correttamente allineato (__alligned__(2))
    }
    
    return 0;
}

void libera_slab(void* ptr) {
    if (!ptr)return;
    if (!puntatore_slab_valido(ptr)) {
        #if DEBUG_ABILITATO
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[SLAB] Errore: puntatore non valido"));
        #else
        send_printf("\r\n[SLAB] Errore: puntatore non valido");
        #endif
        #endif
        return;
    }
    uint8_t indice = ((uint8_t*)ptr - (uint8_t*)buffer_slab) / SLAB_BUF_SLOT_SIZE;
    if (indice >= SLAB_BUF_POOL_COUNT) {
        #if DEBUG_ABILITATO
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[SLAB] Errore: indice buffer non valido"));
        #else
        send_printf("\r\n[SLAB] Errore: indice buffer non valido");
        #endif
        #endif
        return;
    }
    
    cli();
    
    if (bitmap_liberi_slab & (1 << indice)){       //double free corrupt
        #if DEBUG_ABILITATO
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[SLAB] Attenzione: doppia liberazione"));
        #else
        send_printf("\r\n[SLAB] Attenzione: doppia liberazione");
        #endif
        #endif
        sei();
        return;
    }
    
    bitmap_liberi_slab |= (1 << indice);
    contatore_allocati_slab--;
    
    sei();
}

uint8_t conta_liberi_slab(void) {
    uint8_t contatore = 0;
    uint8_t bitmap = bitmap_liberi_slab;
    while (bitmap) {
        if (bitmap & 1) contatore++;
        bitmap >>= 1;
    }
    
    return contatore;
}

void stampa_statistiche_slab(void) {
    uint8_t conteggio_liberi = conta_liberi_slab();
    





    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[SLAB] Statistiche: "));
    char buf[4];
    itoa(conteggio_liberi, buf, 10);
    send_string(buf);
    send_string_P(P("/"));
    itoa(SLAB_BUF_POOL_COUNT, buf, 10);
    send_string(buf);
    send_string_P(P(" liberi ("));
    itoa(SLAB_BUF_SLOT_SIZE, buf, 10);
    send_string(buf);
    send_string_P(P(" byte ciascuno)"));
    #else
    send_printf("\r\n[SLAB] Statistiche: %d/%d liberi (%d byte ciascuno)", conteggio_liberi, SLAB_BUF_POOL_COUNT, SLAB_BUF_SLOT_SIZE);
    #endif
}

#endif