DEVKITPRO := /opt/devkitpro
DEVKITPPC := $(DEVKITPRO)/devkitPPC

TARGET := discselector
BUILD  := build
SRC    := source

SOURCES := $(wildcard $(SRC)/*.c)
OBJS := $(patsubst $(SRC)/%.c,$(BUILD)/%.o,$(SOURCES))

CC := $(DEVKITPPC)/bin/powerpc-eabi-gcc

ARCH := -mrvl -mcpu=750 -meabi -mhard-float

CFLAGS := -O2 -Wall $(ARCH) \
	-I$(DEVKITPRO)/libogc/include \
	-I$(DEVKITPRO)/portlibs/ppc/include

LDFLAGS := $(ARCH) \
	-L$(DEVKITPRO)/libogc/lib/wii \
	-L$(DEVKITPRO)/portlibs/ppc/lib

LIBS := \
	-lasnd \
	-lpng \
	-lz \
	-lfat \
	-lwiiuse \
	-lbte \
	-laesnd \
	-logc \
	-lm

ELF2DOL := $(DEVKITPRO)/tools/bin/elf2dol

all: $(TARGET).dol

$(BUILD):
	mkdir -p $(BUILD)

$(BUILD)/%.o: $(SRC)/%.c | $(BUILD)
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(CC) $(OBJS) $(LDFLAGS) $(LIBS) -o $@

$(TARGET).dol: $(TARGET).elf
	$(ELF2DOL) $< $@

clean:
	rm -rf $(BUILD) $(TARGET).elf $(TARGET).dol
