#pragma once

#include <avr/io.h>
//#include <stdint.h>
//#include <string.h>


/*//////////////////////////////////////////////////////////////////////////////*/
// CPU & UART
#define F_CPU                16000000UL  
#define UART_BAUD            9600

// processi e thread
#define MAX_PROCESSI        2            // Numero massimo di processi
#define MAX_THREADS_PER_PROC 4            // Thread per processo (bitmap su uint8_t)
#define MAX_THREADS_GLOBAL   (MAX_PROCESSI * MAX_THREADS_PER_PROC + 1) // +1 per idle thread

// Dimensione dello stack e contesto
#define DIM_STACK           128           // Dimensione dello stack per thread (byte)
#define DIM_STACK_FRAME   32           // Spazio riservato per salva_contesto + ISR overhead

// Sincronizzazione e IPC
#define MAX_SEMAFORI       1            // Numero massimo di semafori ????
#define DIM_MAILBOX_PAYLOAD         8            // payload massimo mailbox (byte)

// var sistema

//scheduling e preemption
#define TICK_MS              200          //durata di un tick di sistema (ms)
#define USA_TIMER1_TICK      1            //1=usa Timer1 per preemption
#define MAX_PRIORITA         1            //0=alta, 1=bassa

// profiling e diagnostica
#define PROFILING_ABILITATO    1            // 1=report statistiche, 0=off/ffxf
#define PROFILING_REPORT_TICK 50          //Frequenza di report (in tick)

//aging e priorità dinamica
#define CICLI_CAMBIO_PRIO_MIN 1          // tick min cambio priorità
#define CICLI_CAMBIO_PRIO_MAX 2          // tick max cambio priorità    // tick randomico tra questi due 
#define CAMBIO_PRIO_MS        50         // Intervallo massimo per aging (ms)



//kernel features
#define MAILBOX_ABILITATA       0           // 1=abilita sistema mailbox
#define USA_POOL_STATICICO_PROCESSI 1         // 1=pool statico processi (no slab allocator)




#define SLAB_BUF_ABILITATO      1           // 1=buffer slab allocator
#define SLAB_STACK_ABILITATO    1           // 1=stack slab allocator



#define DIM_SLOT_SLAB_BUF    16          //taglia di ciascun buffer (byte)
#define NUM_POOL_SLAB_BUF   6           //numero di buffer
#define DIM_SLOT_SLAB_STACK  DIM_STACK  // Stack per thread (same as DIM_STACK) [compatibilita .old]
#define NUM_POOL_SLAB_STACK MAX_THREADS_GLOBAL //uno stack per thread


//whatchdog
#define USA_WATCHDOG_CHECK          1


#define INTERVALLO_MONITOR_STACK 20         // Controllo uso stack ogni N tick



// Debug & log
#define DEBUG_ABILITATO         0           // 1=enable all debug
#if DEBUG_ABILITATO
  #define UART_DEBUG         1
  #define USA_STRINGHE_PROGMEM 1
  #define SCHEDULER_DEBUG    1
  #define SEM_DEBUG          1
  #define THREAD_DEBUG       1
  #define PROCESSO_DEBUG      1
  #define SYSCALL_DEBUG      1
  #define STACK_DEBUG        1
  #define CONTESTO_DEBUG      1
  #define ENERGIA_DEBUG        1
  #define SHORT_DEBUG        1
  #define ULTRA_SHORT_DEBUG   1
#else
  #define UART_DEBUG         0
  #define USA_STRINGHE_PROGMEM 1
  #define SCHEDULER_DEBUG    1
  #define SEM_DEBUG          1
  #define THREAD_DEBUG       1
  #define PROCESSO_DEBUG      1
  #define SYSCALL_DEBUG      0
  #define STACK_DEBUG        0
  #define CONTESTO_DEBUG      0
  #define ENERGIA_DEBUG        0
  #define SHORT_DEBUG        0
  #define ULTRA_SHORT_DEBUG        0
#endif

// Power management
#define GESTIONE_ENERGIA_ABILITATA    1           // Gestione energetica           (Watchdog wake up )
#define DEEP_SLEEP_MS  20           // tick idle prima deep sleep
#define RISVEGLIO_RIPOSO_WDT 1           // WDT wakeup
#define USA_PIN_INTERRUPTS    1           // interrupt pin-change
#define SISTEMA_IDLE_MS 3           // tick idle prima considerare idle
#define ATTIVITA_RISVEGLIO_MS 2         // tick per uscita deep sleep   (sotrai i due tick)



//ottimizzazioini struct kernel

//ottimizzazioni memoria
#define OTTIMIZZA_DIM_TCB     1           // Usa bit flags per thread control block

// Definizione legacy per compatibilità
#define MAX_THREADS           MAX_THREADS_GLOBAL  //compatibilità old struct thread
#define SLAB_ALLOCATOR_ABILITATO SLAB_BUF_ABILITATO   // compatibilità
#define DIM_BUFFER_SLAB      DIM_SLOT_SLAB_BUF  
#define DIM_POOL_SLAB        NUM_POOL_SLAB_BUF

//maschera di tutti i TID validi, basata su MAX_THREADS_GLOBAL
#define THREADS_BITS_USED     (MAX_THREADS_GLOBAL)

#if THREADS_BITS_USED < 8
  #define THREAD_BITMAP_ALL  ((thread_bitmap_t)((1 << THREADS_BITS_USED) - 1))    
#else
  #define THREAD_BITMAP_ALL  ((thread_bitmap_t)(~(thread_bitmap_t)0))
#endif

//tipo per bit mask dei thread  
/*
uso maschera di tipo diverso cosi da risparmiare 8/16 bit per tenere traccia th ready
*/
#if MAX_THREADS_GLOBAL <= 8
typedef uint8_t thread_bitmap_t;
#define ALL_THREADS_MASK      0xFF
#elif MAX_THREADS_GLOBAL <= 16
typedef uint16_t thread_bitmap_t;
#define ALL_THREADS_MASK      0xFFFF
#else
typedef uint32_t thread_bitmap_t;
#define ALL_THREADS_MASK      0xFFFFFFFF
#endif
