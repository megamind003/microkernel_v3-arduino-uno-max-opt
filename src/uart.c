#include "uart.h"
#include "config.h"


#include <avr/io.h>
#include <stdio.h>
#include <stdarg.h>
#include <util/delay.h>
#include <avr/pgmspace.h>       

#if USA_STRINGHE_PROGMEM
#define UART_BUFFER_SIZE 12

#else

#define UART_BUFFER_SIZE 16
#endif


//zero tick delay
#define UART_CHAR_DELAY_MS 0


// [ qui mi ha pesantemente aiutato l IA: ]

void inizializza_uart(void) {
    // Calcola il valore del registro UBRR per il baudrate
    uint16_t ubrr = F_CPU / 16 / UART_BAUD - 1;
    
    // Imposta il baudrate
    UBRR0H = (uint8_t)(ubrr >> 8);
    UBRR0L = (uint8_t)ubrr;
    
    // Abilita solo trasmettitore (no RX per risparmiare risorse)
    UCSR0B = (1 << TXEN0);
    
    // Imposta formato frame: 8 data, 1 stop bit
    UCSR0C = (3 << UCSZ00);
    
    // Attesa breve per stabilizzazione
    _delay_ms(10);
    
    // Invia newline iniziale
    send_char('\r');
    send_char('\n');
}

void send_char(char c) {
    // Attendi che il buffer di trasmissione sia vuoto
    loop_until_bit_is_set(UCSR0A, UDRE0);
    
    // Invia CR prima di LF
    if (c == '\n') {
        UDR0 = '\r';
        loop_until_bit_is_set(UCSR0A, UDRE0);
    }
    
    // Invia il dato
    UDR0 = c;
    
    // Attendi completamento
    loop_until_bit_is_set(UCSR0A, UDRE0);
}

// Funzione per output stringa normale
void send_string(const char *str) {
    while (*str) {
        send_char(*str++);
    }
}

// Funzione efficiente per output stringa da PROGMEM
void send_string_P(const char *str) {
    char c;
    while ((c = pgm_read_byte(str++))) {
        send_char(c);
    }
}

#if !USA_STRINGHE_PROGMEM
// Funzione di output per UART (usata solo quando PROGMEM non è abilitato)
static int stream_send_char(char c, FILE *stream) {
    (void)stream; // Sopprime il warning unused parameter
    send_char(c);
    return 0;
}

static FILE uart_stdout;
#endif

// Implementazione ridotta di printf per risparmiare memoria
void send_printf(const char* fmt, ...) {
    static uint8_t occupato = 0;
    
    // Se già in uso, salta questa stampa per evitare ricorsione
    if (occupato) return;
    occupato = 1;
    
#if USA_STRINGHE_PROGMEM
    // In modalità PROGMEM, gestiamo solo formati semplici per risparmiare RAM
    char buffer[UART_BUFFER_SIZE];
    va_list args;
    
    va_start(args, fmt);
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    va_end(args);
    
    // Invia caratteri senza delay
    for (char* c = buffer; *c != '\0'; c++) {
        send_char(*c);
    }
#else
    // Usa le funzioni stdio se non ottimizziamo per la memoria
    if (!stdout) {
        // Inizializza stdout se necessario
        fdev_setup_stream(&uart_stdout, stream_send_char, NULL, _FDEV_SETUP_WRITE);
        stdout = &uart_stdout;
    }
    
    va_list args;
    va_start(args, fmt);
    vfprintf(stdout, fmt, args);
    va_end(args);
#endif
    
    occupato = 0;
}

