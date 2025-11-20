#pragma once
#include "config.h"
#include <avr/pgmspace.h>
#include <stdint.h>
#include <stdio.h>

void inizializza_uart(void);


//supporto
void send_char(char c);

void send_string(const char *str);  //output stringa normale

// Funzioni per stringhe in memoria flash
void send_string_P(const char *str); //output stringa da PROGMEM  (piu veloce e meno "pesante")

//layer compatibilita per .old
void send_printf(const char *fmt, ...); 

// Macro PROGMEM per funzioni che la usano 
#define P(str) PSTR(str)


// per init main
//invia un messaggio di log se il debug UART è abilitato
#define log_info_P(msg) if (UART_DEBUG) { uart_invia_stringa_P(P(msg)); }
#define log_status_P(msg, ch) if (UART_DEBUG) { uart_invia_stringa_P(P(msg)); uart_invia_carattere(ch); }
