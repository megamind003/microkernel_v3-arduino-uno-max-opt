#include "idle.h"
#include <avr/sleep.h>
#include <avr/power.h>
#include <avr/interrupt.h>
#include "scheduler.h"
#include "uart.h"
#include <util/delay.h>
#include <avr/wdt.h>
#include "config.h"
#include "board.h"
#include "interrupts.h"

//var globali minimizzazione uso memoria
static uint8_t contatore_idle = 0;
static uint8_t cicli_senza_lavoro = 0;
static uint8_t riposo_profondo_attivato = 0;
static uint8_t contatore_attivita_risveglio = 0;

extern uint8_t conta_semafori;
extern sem_t *lista_semafori[];

void inizializza_idle(void) {
    // Spegne periferiche non usate     // usata IA
    PRR = (1 << PRADC)  |  // ADC
          (1 << PRTWI)  |  // TWI/I2C
          (1 << PRSPI);    // SPI
    
    contatore_idle = 0;
    cicli_senza_lavoro = 0;
    riposo_profondo_attivato = 0;
    contatore_attivita_risveglio = 0;
    
    board_set_mod_sleep_personalizzata(SLEEP_MODE_IDLE);    // firmware si sveglia, init idle 
}

uint8_t check_idle(void) {
    /*Il sistema è inattivo quando:
        1. Nessun thread è pronto (TH READY) e ce solo th idle
        2. Nessun thread è in attesa nelle code dei semafori 
    */

    //1
    if (ready_mask != 0) {
        return 0; 
    }
    
    //2
    for (uint8_t i = 0; i < conta_semafori; i++) {
        if (lista_semafori[i]->count > 0 || lista_semafori[i]->num_in_attesa > 0) {
            return 0;
        }
    }
    
    return 1;
}

static void entra_sleep_leggero(void) {
    cli();
    sleep_enable();
    sei();
    sleep_cpu();
    sleep_disable();
}


//IA
// Funzione per disabilitare tutte le periferiche tranne quelle necessarie per il risveglio
static void disabilita_periferiche_inutilizzate(void) {
    // Spegni quante più periferiche possibili
    power_adc_disable();
    power_spi_disable();
    power_twi_disable();
    
    // Mantieni solo ciò che è necessario per il risveglio
    // Timer1 è necessario per WDT e tick di sistema
    power_timer0_enable();
}



void esegui_idle(void) {
    while (1) {
        contatore_idle++;
        
        if (check_idle()) {
            cicli_senza_lavoro++;
            if (cicli_senza_lavoro >= DEEP_SLEEP_MS && GESTIONE_ENERGIA_ABILITATA && !riposo_profondo_attivato) {
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[I] Sistema inattivo, entro in riposo profondo"));
                #else
                send_printf("\r\n[I] Sistema inattivo, entro in riposo profondo");
                #endif

                //aspetta , altrimenti non carica o corrompe
                _delay_ms(100);
                cli();
                board_set_mod_sleep_personalizzata(SLEEP_MODE_PWR_DOWN);

                #if USA_WATCHDOG_CHECK
                wdt_reset();
                wdt_enable(WDTO_1S);
                WDTCSR |= (1 << WDIE);
                #endif
                
                #if USA_PIN_INTERRUPTS
                PCICR |= (1 << PCIE0);
                PCMSK0 |= (1 << PCINT0);
                #endif
                disabilita_periferiche_inutilizzate();

                riposo_profondo_attivato = 1;       //flag
                sei();
                
                _delay_ms(10);      //dopo re enable degli interrupt , aspetta caricameto
                
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[I] Riposo profondo attivo"));
                #else
                send_printf("\r\n[I] Riposo profondo attivo - risveglio via INT0/PCINT");
                #endif
                _delay_ms(10);
                

                #if !RISVEGLIO_RIPOSO_WDT && !USA_WATCHDOG_CHECK
                wdt_disable();
                #endif
                
                while (1) {                    
                    cli();
                    if (!check_idle()){     //ci stanno th in attesa ?
                        contatore_attivita_risveglio++;
                        if (contatore_attivita_risveglio >= ATTIVITA_RISVEGLIO_MS) {
                            break;
                        }
                    }else{
                        contatore_attivita_risveglio = 0;
                    }
                    //sleep cpu 
                    sleep_enable();
                    sei();
                    sleep_cpu();
                    sleep_disable();
                }
                riposo_profondo_attivato = 0;
                cicli_senza_lavoro = 0;
                contatore_attivita_risveglio = 0;
                board_set_mod_sleep_personalizzata(SLEEP_MODE_IDLE);
                power_all_enable();
                
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[I] Risvegliato dal riposo profondo"));
                #else
                send_printf("\r\n[I] Risvegliato dal riposo profondo");
                #endif
            } else if (!riposo_profondo_attivato){
                entra_sleep_leggero();
            }
        } else {
            cicli_senza_lavoro = 0;
            riposo_profondo_attivato = 0;
            contatore_attivita_risveglio = 0;
            if ((contatore_idle & 0x1F) == 0) {
                #if USA_STRINGHE_PROGMEM
                send_string_P(P("\r\n[I]"));
                #else
                send_printf("\r\n[I]");
                #endif
            }
            
            board_set_mod_sleep_personalizzata(SLEEP_MODE_IDLE);
            entra_sleep_leggero();
        }
        
        //.old yeald .> sched preemptive
    }
}

uint8_t deep_sleep(void) {
    return riposo_profondo_attivato;
}
