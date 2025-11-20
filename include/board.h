#pragma once
#include <stdint.h>

//inizializza scheda e GPIO (per futuro controllo hardware)
void board_init(void);

void board_config_risparmio_energia(void);

//ottiene la modalità sleep attuale 
uint8_t board_set_sleep(void);

void board_set_mod_sleep_personalizzata(uint8_t mode);

// aefinizione pin board arduino Uno R3
#define LED_PIN    (1<<5)  //PB5 = D13 
#define BUTTON_PIN (1<<6)  //PB6 = D12