
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/sleep.h>
#include "interrupts.h"
#include "config.h"
#include "scheduler.h"
#include <avr/wdt.h>
#include "uart.h"
#include "idle.h"
#include "board.h"
#include "semaphore.h"
#include "context_switch.h"

static volatile uint8_t tick_riposo_profondo = 0;
static volatile uint8_t flag_sistema = 0;       //0 run , 1 idle -> deep sleep dopo n tick
#define FLAG_RIPOSO_PROFONDO 0x01

//se non si ferma, si corrompe la memoria -> riavvio firmware
void disabilita_watchdog(void) {
    cli();
    wdt_reset();
    MCUSR &= ~(1<<WDRF);
    WDTCSR |= (1<<WDCE) | (1<<WDE);
    WDTCSR = 0x00;
    sei();
}

void configura_interrupt_watchdog(void) {
    cli();
    wdt_reset();
    MCUSR &= ~(1<<WDRF);
    WDTCSR |= (1<<WDCE) | (1<<WDE);
    WDTCSR = (1<<WDIE) | (1<<WDP2) | (1<<WDP1);
    sei();
}

void inizializza_interrupt(void) {
    disabilita_watchdog();
    


//IA
#if USA_TIMER1_TICK
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS12) | (1 << CS10);
    OCR1A = (F_CPU / 1024 / (1000 / TICK_MS)) - 1;
    TIMSK1 = (1 << OCIE1A);
    TIFR1 = (1 << OCF1A);
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INT] Timer1 inizializzato"));
    #else
    send_printf("\r\n[INT] Timer1 inizializzato, OCR1A=%d", OCR1A);
    #endif
#endif

#if USA_WATCHDOG_CHECK
    configura_interrupt_watchdog();
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INT] Watchdog inizializzato"));
    #else
    send_printf("\r\n[INT] Watchdog inizializzato");
    #endif
#endif


//ia
    // Configurazione pin esterno INT0 (PD2, Digital Pin 2 su Arduino)
    EICRA = (1 << ISC01);   // Trigger INT0 su fronte discendente
    EIMSK = (1 << INT0);    // Abilita INT0

    // Configurazione pin change interrupt per PB6 (BUTTON_PIN, Digital pin 12)
    PCICR = (1 << PCIE0);   // Abilita PCINT[7:0] su PORTB
    PCMSK0 = BUTTON_PIN;    // Abilita il pin del pulsante (PB6) come fonte di interrupt
    
    #if USA_STRINGHE_PROGMEM
    send_string_P(P("\r\n[INT] Interruzioni esterne inizializzate"));
    #else
    send_printf("\r\n[INT] Interruzioni esterne inizializzate");
    #endif
}

void prepara_per_deep_sleep(void) {
    flag_sistema |= FLAG_RIPOSO_PROFONDO;
    tick_riposo_profondo = 0;
    
#if USA_WATCHDOG_CHECK
    configura_interrupt_watchdog();     //permette di rivegliare l arduino se arrivassero nuovi th da servire
#endif
}

void ripristina_deep_sleep(void) {
    flag_sistema &= ~FLAG_RIPOSO_PROFONDO;
    tick_riposo_profondo = 0;    
#if USA_TIMER1_TICK
    TCCR1B = (1 << WGM12) | (1 << CS12) | (1 << CS10);
    TIMSK1 = (1 << OCIE1A);
#endif
}

ISR(TIMER1_COMPA_vect) {
    tick_scheduler();
    //per scheduler .old

    if (richiesta_yield) {
        richiesta_yield = false;
        thread_t *prossimo = trova_prossimo_thread();
        if (prossimo) {
            context_switch(prossimo);
        }
    }
}

#if USA_WATCHDOG_CHECK
ISR(WDT_vect) {
    wdt_reset();
    if (deep_sleep()) {
        tick_riposo_profondo++;
        
        if (tick_riposo_profondo % 4 == 0) {
            #if USA_STRINGHE_PROGMEM
            send_string_P(P("\r\n[WDT] Tick sleep "));
            send_char('0' + tick_riposo_profondo);
            #else
            send_printf("\r\n[WDT] Tick sleep %d", tick_riposo_profondo);
            #endif
        }
    } else {
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[WDT] Tick watchdog"));
        #else
        send_printf("\r\n[WDT] Tick watchdog");
        #endif
    }
    
    
    if (richiesta_yield) {
        richiesta_yield = false;
        thread_t *prossimo = trova_prossimo_thread();
        if (prossimo) {
            context_switch(prossimo);
        }
    }
}
#endif


ISR(INT0_vect) {
    if (deep_sleep()) {
        ripristina_deep_sleep();
        board_set_mod_sleep_personalizzata(SLEEP_MODE_IDLE);
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[INT] Risveglio da INT0 esterno"));
        #else
        send_printf("\r\n[INT] Risveglio da INT0 esterno");
        #endif
    }
    
    // th yeld spontaneo o abort?



    if (richiesta_yield) {
        richiesta_yield = false;
        thread_t *prossimo = trova_prossimo_thread();
        if (prossimo) {
            context_switch(prossimo);
        }
    }
}


ISR(PCINT0_vect) {
    if (deep_sleep()) {
        ripristina_deep_sleep();
        board_set_mod_sleep_personalizzata(SLEEP_MODE_IDLE);
        #if USA_STRINGHE_PROGMEM
        send_string_P(P("\r\n[INT] Risveglio da pressione pulsante"));
        #else
        send_printf("\r\n[INT] Risveglio da pressione pulsante");
        #endif
    }
    
    
    if (richiesta_yield) {
        richiesta_yield = false;
        thread_t *prossimo = trova_prossimo_thread();
        if (prossimo) {
            context_switch(prossimo);
        }
    }
}
