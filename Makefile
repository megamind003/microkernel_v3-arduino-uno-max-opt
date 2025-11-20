#per far partire la giosta, si usa 
#	make clean all upload client run_client
# e inizia a stampare su seriale

MCU        := atmega328p
F_CPU      := 16000000UL
PORT       := /dev/ttyACM0
BAUDRATE   := 115200
PROG_CMD   := arduino

CC         := avr-gcc
HOST_CC    := gcc			# questo mi server per compilare il programma sul computer che legge da client
OBJCOPY    := avr-objcopy
AVRDUDE    := avrdude

INCDIRS    := -Iinclude

SRC        := $(wildcard src/*.c)
OBJS       := $(SRC:.c=.o)

TARGET_ELF := firmware.elf
TARGET_HEX := firmware.hex

#CFLAGS  := -mmcu=$(MCU) -DF_CPU=$(F_CPU) -Os -std=gnu11 -Wall -Wextra $(INCDIRS) -ffunction-sections -fdata-sections -mcall-prologues -ffreestanding
#LDFLAGS := -mmcu=$(MCU) -Wl,--gc-sections -Wl,-Map=firmware.map -Wl,--relax -Wl,--strip-all

CFLAGS := -mmcu=$(MCU) -DF_CPU=$(F_CPU) -std=gnu11 -Wall -Wextra $(INCDIRS) \
          -Os -ffunction-sections -fdata-sections -fno-ident \
          -fno-asynchronous-unwind-tables -fno-unwind-tables \
          -fomit-frame-pointer -fno-exceptions -fno-strict-aliasing \
          -fmerge-all-constants -fno-common -mcall-prologues -flto \
          -fno-builtin-* -fuse-linker-plugin

LDFLAGS := -mmcu=$(MCU) \
           -Wl,--gc-sections -Wl,--relax -Wl,--strip-all \
           -Wl,--sort-section=alignment \
           -Wl,-Map=firmware.map -Wl,--no-undefined -flto



.PHONY: all upload clean tests size client

all: $(TARGET_HEX) size

$(TARGET_ELF): $(OBJS)
	$(CC) $(LDFLAGS) -o $@ $^

%.o: %.c
	$(CC) $(CFLAGS) -c -o $@ $<

$(TARGET_HEX): $(TARGET_ELF)
	$(OBJCOPY) -O ihex -R .eeprom $< $@

upload: $(TARGET_HEX)
	$(AVRDUDE) -p $(MCU) -c $(PROG_CMD) -P $(PORT) \
	           -b $(BAUDRATE) -D -U flash:w:$<:i




# IA (ha convertito uno script python in ""makefile"")
size: $(TARGET_ELF)
	avr-size --mcu=$(MCU) -C $(TARGET_ELF)
	@echo "Checking memory usage..."
	@avr-size -A $(TARGET_ELF) | grep ".bss" | awk '{print "BSS section size: " $$2 " bytes"}'
	@avr-size -A $(TARGET_ELF) | grep ".data" | awk '{print "Data section size: " $$2 " bytes"}'
	@avr-size -A $(TARGET_ELF) | grep ".text" | awk '{print "Text section size: " $$2 " bytes"}'
	@total_ram=$$(avr-size -A $(TARGET_ELF) | grep ".bss\|.data" | awk '{s+=$$2} END {print s}'); \
	echo "Total RAM usage: $$total_ram bytes of 2048 bytes (ATmega328P)"; \
	if [ $$total_ram -gt 2048 ]; then echo "WARNING: RAM usage exceeds available memory!"; fi

clean:
	rm -f $(OBJS) $(TARGET_ELF) $(TARGET_HEX) firmware.map
	rm -f $(CLIENT_BIN)
#	$(MAKE) -C tests clean
#
#tests:
#	$(MAKE) -C tests all
#

CLIENT_SRCS := serial_simple.c
CLIENT_BIN  := serial_simple

$(CLIENT_BIN): $(CLIENT_SRCS)
	$(HOST_CC) -Wall -o $@ $<

.PHONY: client run_client

client: $(CLIENT_BIN)

run_client: client
	@echo "mine client"
	./$(CLIENT_BIN) $(PORT) 9600



##DEBUG_FLAG="-D_FORTIFY_SOURCE=3 -g3 -Og -fvar-tracking -fno-omit-frame-pointer -fsanitize=address,undefined,leak -Wall -Wextra -Wpedantic -Wconversion -Wsign-conversion -Wshadow -D_FORTIFY_SOURCE=2 -fstack-protector-strong -fanalyzer -fno-optimize-sibling-calls -fno-common -lrt -lpthread -lm"
###PERFORMANCE_FLAG=" -D_FORTIFY_SOURCE=3 -O3 -Wall -Wextra -pedantic -lrt -lpthread -lm -pipe -fconserve-stack -fstack-reuse=all -fbranch-target-load-optimize  -floop-unroll-and-jam -floop-nest-optimize -flto=auto -fuse-linker-plugin -fvisibility=hidden -march=native -mtune=native -ffunction-sections"
##
##
##

##PERFORMANCE_FLAG="-D_FORTIFY_SOURCE=3 -O3 -flto=auto -fuse-linker-plugin
##-march=native -mtune=native -fomit-frame-pointer -funroll-loops -floop-unroll-and-jam
##-floop-nest-optimize -ftree-loop-distribution -ftree-loop-vectorize -fpredictive-commoning
##-ffunction-sections -fdata-sections -fipa-pta -fmodulo-sched -fmodulo-sched-allow-regmoves
##-fgcse-sm -fgcse-las -fweb -frename-registers -fsched-pressure -fbranch-target-load-optimize
##-fconserve-stack -fstack-reuse=all -fno-stack-protector -fno-asynchronous-unwind-tables
##-fno-unwind-tables -fvisibility=hidden -Wl,--gc-sections -Wl,--strip-all -Wl,-O3
##-Wl,--as-needed -s -pipe -fno-semantic-interposition -fno-plt -fno-common
##-ftracer -fdevirtualize-at-ltrans -fno-printf-return-value -fno-align-functions
##-fno-align-labels -fno-align-jumps -fno-align-loops -fno-exceptions
##-fno-unroll-loops -fno-strict-aliasing
##-ffast-math -fassociative-math -freciprocal-math -fno-signed-zeros
##-fno-leading-underscore -fno-ident -Wl,-z,norelro -Wl,-z,now -Wl,-z,noexecstack
##-Wl,--no-undefined -Wl,--hash-style=gnu -Wl,--sort-common -Wl,--build-id=none"																			
##
