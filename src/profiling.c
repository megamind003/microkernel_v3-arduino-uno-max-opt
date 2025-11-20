#include "profiling.h"
#include "scheduler.h"
#include "thread.h"
#include "uart.h"
#include <string.h>
#include <stdlib.h>
#include <avr/pgmspace.h>

#if PROFILING_ABILITATO

//profile
static uint8_t contatore_tick_profilo[MAX_THREADS_GLOBAL];
static uint32_t ultimo_tick_report_profilo;


//conta quante volte il th ha subito context-switch IN/OUT
static uint8_t profilo_cs_in[MAX_THREADS_GLOBAL];
static uint8_t profilo_cs_out[MAX_THREADS_GLOBAL];


// Flag di overflow (impostati quando i contatori raggiungono UINT8_MAX)        ->TODO impostare dinamicamente tipo
static uint8_t flag_overflow;
#define OVERFLOW_TICK  0x01
#define OVERFLOW_CS_IN  0x02
#define OVERFLOW_CS_OUT 0x04

void inizializza_profiling(void) {
    memset(contatore_tick_profilo, 0, sizeof(contatore_tick_profilo));
    memset(profilo_cs_in, 0, sizeof(profilo_cs_in));
    memset(profilo_cs_out, 0, sizeof(profilo_cs_out));
    flag_overflow = 0;
    ultimo_tick_report_profilo = ottieni_tick_sistema();
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[PROF] Sistema inizializzato"));
    #else
    send_printf("\r\n[PROF] Sistema inizializzato");
    #endif
}

void registra_tick_profiling(uint8_t tid) {
    if (tid < MAX_THREADS_GLOBAL) {
        //controlla potenziali overflows
        if (contatore_tick_profilo[tid] < UINT8_MAX) {
            contatore_tick_profilo[tid]++;
        }else{
            flag_overflow |= OVERFLOW_TICK;     //fuck
        }
    }
}

void registra_cs_out_profiling(uint8_t tid) {
    if (tid < MAX_THREADS_GLOBAL) {
        if (profilo_cs_out[tid] < UINT8_MAX) {
            profilo_cs_out[tid]++;
        }else {
            flag_overflow |= OVERFLOW_CS_OUT;
        }
    }
}

void registra_cs_in_profiling(uint8_t tid) {
    if (tid < MAX_THREADS_GLOBAL) {
        if (profilo_cs_in[tid] < UINT8_MAX){
            profilo_cs_in[tid]++;
        } else {
            flag_overflow |= OVERFLOW_CS_IN;
        }
    }
}

uint8_t report_profiling_se_scaduto(void){
    uint32_t adesso = ottieni_tick_sistema();
    if(adesso - ultimo_tick_report_profilo >= PROFILING_REPORT_TICK) {
        genera_report_profiling();
        return 1;


    }
    return 0;
}

//ho cercato di implementare una mia funzione per evitare di includewre tutto stdio
static char* converti_long_stringa(uint32_t valore, char* risultato) {
    char* ptr = risultato;
    char* ptr1 = risultato;
    char carattere_tmp;
    uint32_t valore_tmp;
    
    //costruisco str,dall ultimo n
    do{
        valore_tmp = valore;
        valore /= 10;
        *ptr++ = "0123456789"[valore_tmp - valore * 10];
    }while (valore);
    *ptr-- = '\0';
    
    //reverse
    while (ptr1 < ptr) {
        carattere_tmp = *ptr;
        *ptr-- = *ptr1;
        *ptr1++ = carattere_tmp;
    }
    
    return risultato;
}

void genera_report_profiling(void) {
    uint32_t adesso = ottieni_tick_sistema();
    uint32_t trascorso = adesso - ultimo_tick_report_profilo;
    ultimo_tick_report_profilo = adesso;
    char buf[12];
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[PROF] Report al tick "));
    converti_long_stringa(adesso, buf);
    send_string(buf);
    
    if (flag_overflow) {
        send_string_P(P(" (OVERFLOW)"));
    }
    #else
    send_printf("\r\n[PROF] Report al tick %lu%s", adesso, 
                flag_overflow ? " (OVERFLOW)" : "");
    #endif
    
    // per ogni thread esistente
    for (uint8_t tid = 0; tid < MAX_THREADS_GLOBAL; tid++){
        thread_t *t = pool_threads[tid];
        if (t && get_th_state(t) != TH_TERMINATO) {
            // Calcola percentuale tempo = tick_count / tempo trascorso * 100
            uint8_t percentuale = (trascorso > 0) ? ((contatore_tick_profilo[tid] * 100) / trascorso) : 0;
            
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n  T"));
            send_char('0' + tid);
            send_string_P(P(": "));
            
            itoa(contatore_tick_profilo[tid], buf, 10);
            send_string(buf);
            
            send_string_P(P(" tick ("));
            
            itoa(percentuale, buf, 10);
            send_string(buf);
            
            send_string_P(P("%), CS_in="));
            
            itoa(profilo_cs_in[tid], buf, 10);
            send_string(buf);
            
            send_string_P(P(", CS_out="));
            
            itoa(profilo_cs_out[tid], buf, 10);
            send_string(buf);
            #else
            send_printf("\r\n  T%u: %u tick (%u%%), CS_in=%u, CS_out=%u",tid, contatore_tick_profilo[tid], percentuale,profilo_cs_in[tid], profilo_cs_out[tid]);
            #endif
        }
    }
    
    // Reset parziale o totale dei contatori
    memset(contatore_tick_profilo, 0, sizeof(contatore_tick_profilo));
    memset(profilo_cs_in, 0, sizeof(profilo_cs_in));
    memset(profilo_cs_out, 0, sizeof(profilo_cs_out));
    flag_overflow = 0;
}

#endif // PROFILING_ABILITATO 