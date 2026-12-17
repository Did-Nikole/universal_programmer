# STM32F405RGT6 Bare-Metal Firmware & Host Unit Test Makefile

ARM_CC      := arm-none-eabi-gcc
ARM_OBJCOPY := arm-none-eabi-objcopy
ARM_SIZE    := arm-none-eabi-size
HOST_CC     := gcc

BUILD_DIR   := build
OBJ_DIR     := $(BUILD_DIR)/arm_obj

MCU_FLAGS   := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
ARM_CFLAGS  := $(MCU_FLAGS) -std=c11 -Wall -Wextra -Wpedantic -O2 -g \
               -ffunction-sections -fdata-sections -Iinc -MMD -MP
ARM_LDFLAGS := $(MCU_FLAGS) -Tld/stm32f405rg.ld -Wl,--gc-sections \
               -Wl,-Map=$(BUILD_DIR)/stm32f405_programmer.map --specs=nano.specs --specs=nosys.specs

FW_SRCS := \
	src/startup_stm32f405.c \
	src/system_stm32f405.c \
	src/ws2812b.c \
	src/oled_ssd1306.c \
	src/upkg_stream.c \
	src/report_log.c \
	src/menu_fsm.c \
	src/target_swd.c \
	src/target_jtag.c \
	src/target_updi.c \
	src/target_spi_i2c.c \
	src/wifi_bridge.c \
	src/main.c

FW_OBJS := $(patsubst src/%.c,$(OBJ_DIR)/%.o,$(FW_SRCS))
DEPS    := $(FW_OBJS:.o=.d)

ELF := $(BUILD_DIR)/stm32f405_programmer.elf
BIN := $(BUILD_DIR)/stm32f405_programmer.bin
HEX := $(BUILD_DIR)/stm32f405_programmer.hex

HOST_TEST_BIN := $(BUILD_DIR)/test_stm32f405_fw
HOST_TEST_SRCS := \
	src/upkg_stream.c \
	src/report_log.c \
	src/menu_fsm.c \
	src/ws2812b.c \
	tests/test_firmware.c

.PHONY: all build test clean

all: build

build: $(ELF) $(BIN) $(HEX)
	$(ARM_SIZE) $(ELF)

$(ELF): $(FW_OBJS) ld/stm32f405rg.ld
	@mkdir -p $(dir $@)
	$(ARM_CC) $(FW_OBJS) $(ARM_LDFLAGS) -o $@

$(BIN): $(ELF)
	$(ARM_OBJCOPY) -O binary $< $@

$(HEX): $(ELF)
	$(ARM_OBJCOPY) -O ihex $< $@

$(OBJ_DIR)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(ARM_CC) $(ARM_CFLAGS) -c $< -o $@

test:
	@mkdir -p $(BUILD_DIR)
	$(HOST_CC) -std=c11 -Wall -Wextra -Wpedantic -O2 -DHOST_TEST -Iinc $(HOST_TEST_SRCS) -o $(HOST_TEST_BIN)
	./$(HOST_TEST_BIN)

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
