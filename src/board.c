#include "board.h"
#include "config.h"
#include <avr/io.h>
#include <util/delay.h>
#include <stdio.h>
#include <avr/power.h>
#include <avr/sleep.h>

// ho scelto di usare timer1 piuttosto che timer0 perche conta a 16 bit, percio non rischio overflow



static uint8_t modalita_sleep_corrente = SLEEP_MODE_IDLE;

uint8_t board_set_sleep(void) {
    return modalita_sleep_corrente;
}

//ovverride
void board_set_mod_sleep_personalizzata(uint8_t mode) {
    modalita_sleep_corrente = mode;
    set_sleep_mode(mode);
}


// qui mi ha aiutato AI  //
void board_config_risparmio_energia(void) {
    // Disabilita moduli non utilizzati tramite Power Reduction Register
    power_adc_disable();      // ADC
    power_spi_disable();      // SPI
    power_twi_disable();      // I2C (TWI)
    
    // Non disabilitiamo USART0 perché è usato per il debug
    // Non disabilitiamo TIMER1 perché è usato per il tick di sistema
    
    // Imposta tutte le porte inutilizzate come input con pull-up
    // per evitare stati flottanti che consumano energia
    
    // ATmega328P ha solo PORTB, PORTC e PORTD
    
    // Configura PORTB - mantieni LED e BUTTON come configurati in board_init
    // Gli altri pin come input con pull-up
    uint8_t maschera_portb = ~(LED_PIN | BUTTON_PIN);
    DDRB &= ~maschera_portb;   // Input
    PORTB |= maschera_portb;   // Pull-up
    
    // Configura PORTC (pin analogici su Arduino Uno)
    // Su Arduino Uno questi sono A0-A5
    DDRC = 0x00;   // Tutti input
    PORTC = 0xFF;  // Attiva pull-up su tutti
    
    // Configura PORTD - Mantieni pin USART (PD0=RX, PD1=TX)
    // Gli altri come input con pull-up
    DDRD &= ~((1<<2)|(1<<3)|(1<<4)|(1<<5)|(1<<6)|(1<<7));  // Input
    PORTD |= ((1<<2)|(1<<3)|(1<<4)|(1<<5)|(1<<6)|(1<<7));  // Pull-up
}

// Inizializza I/O e timer0 per tick ms
void board_init(void) {
    // LED come output, manteniamo spento all'avvio
    DDRB |= LED_PIN;
    PORTB &= ~LED_PIN;
    
    // Pulsante con pull-up interno
    DDRB &= ~BUTTON_PIN;
    PORTB |= BUTTON_PIN;
    
    // timer0 è disabilitato - usiamo Timer1 per lo scheduler
    TCCR0A = TCCR0B = OCR0A = 0;
    
    // Inizializzazione per risparmio energetico
    board_config_risparmio_energia();
    
    // Configurazione iniziale modalità sleep
    board_set_mod_sleep_personalizzata(SLEEP_MODE_IDLE);  // Modalità iniziale meno profonda
}
