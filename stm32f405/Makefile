# STM32F4 Bare-Metal Firmware, SD-Card Bootloader Submodule & Host Unit Tests
# Supported MCU targets (all 1024 KB Flash: 64 KB Bootloader + 960 KB App):
#   make MCU=f429zi build   (STM32F429ZIT6 LQFP144 + 512KB FMC SRAM, chip_id 0x00000419)
#   make MCU=f429vg build   (default: STM32F429VGT6, chip_id 0x00000419)
#   make MCU=f407vg build   (STM32F407VGT6,          chip_id 0x00000413)
#   make MCU=f405rg build   (STM32F405RGT6,          chip_id 0x00000413)

ARM_CC      := arm-none-eabi-gcc
ARM_OBJCOPY := arm-none-eabi-objcopy
ARM_SIZE    := arm-none-eabi-size
HOST_CC     := gcc

MCU         ?= f429zi
VERSION     ?= 1.0.0

ifeq ($(MCU),f429zi)
  MCU_DEFINE := -DTARGET_F429ZI -DBOARD_HAS_FMC_SRAM=1
  BOOT_MCU   := stm32f429zit6
  SD_CD_PORT := D
  SD_CD_PIN  := 3
else ifeq ($(MCU),f429vg)
  MCU_DEFINE := -DTARGET_F429VG
  BOOT_MCU   := stm32f429zgt6
  SD_CD_PORT := B
  SD_CD_PIN  := 15
else ifeq ($(MCU),f407vg)
  MCU_DEFINE := -DTARGET_F407VG
  BOOT_MCU   := stm32f407zgt6
  SD_CD_PORT := B
  SD_CD_PIN  := 15
else ifeq ($(MCU),f405rg)
  MCU_DEFINE := -DTARGET_F405RG
  BOOT_MCU   := stm32f405rgt6
  SD_CD_PORT := B
  SD_CD_PIN  := 15
else
  $(error Unsupported MCU '$(MCU)'. Use MCU=f405rg, MCU=f407vg, MCU=f429vg, or MCU=f429zi)
endif

BUILD_DIR    := build
OBJ_DIR      := $(BUILD_DIR)/arm_obj

# --- Git Submodule: stm32_sdcard_bootloader (64 KB @ 0x08000000, Sectors 0..3) ---
BOOT_DIR       := bootloader
BOOT_NAME      := uprog_$(MCU)
BOOT_OUT_DIR   := $(BOOT_DIR)/build/$(BOOT_NAME)
BOOT_CONFIG_H  := $(BOOT_OUT_DIR)/boot_config.h
BOOT_MAKE_ARGS := \
	BUILD_NAME=$(BOOT_NAME) \
	MCU=$(BOOT_MCU) \
	CLK_SOURCE=hse \
	HSE_HZ=16000000 \
	LED_TYPE=ws2812b \
	LED_PORT=B \
	LED_PIN=2 \
	SD_BUS_WIDTH=4 \
	SD_DETECT_MODE=hw \
	SD_CD_PORT=$(SD_CD_PORT) \
	SD_CD_PIN=$(SD_CD_PIN) \
	SD_CD_ACTIVE_LOW=1 \
	USE_EEPROM=1 \
	EEPROM_I2C_PORT=B \
	EEPROM_SCL_PIN=6 \
	EEPROM_SDA_PIN=7 \
	APP_ADDRESS=0x08010000 \
	VERSION=$(VERSION)

BOOT_ELF  := $(BUILD_DIR)/bootloader.elf
BOOT_BIN  := $(BUILD_DIR)/bootloader.bin
BOOT_HEX  := $(BUILD_DIR)/bootloader.hex

# --- Main Application (960 KB @ 0x08010000, Sectors 4..11, .app_header @ 0x08010200) ---
MCU_FLAGS    := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
ARM_CFLAGS   := $(MCU_FLAGS) -std=c11 -Wall -Wextra -Wpedantic -O2 -g $(MCU_DEFINE) \
                -ffunction-sections -fdata-sections -Iinc -I$(BOOT_OUT_DIR) -isystem $(BOOT_DIR)/include -MMD -MP
SUBMOD_CFLAGS := $(MCU_FLAGS) -std=c11 -Wall -Wextra -O2 -g $(MCU_DEFINE) \
                 -ffunction-sections -fdata-sections -I$(BOOT_OUT_DIR) -I$(BOOT_DIR)/include -MMD -MP
ARM_LDFLAGS  := $(MCU_FLAGS) -Tld/stm32f405rg.ld -Wl,--gc-sections \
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

APP_BOOT_OBJS := \
	$(OBJ_DIR)/boot_version.o \
	$(OBJ_DIR)/boot_status.o \
	$(OBJ_DIR)/boot_state_store.o \
	$(OBJ_DIR)/boot_i2c_eeprom.o

FW_OBJS := $(patsubst src/%.c,$(OBJ_DIR)/%.o,$(FW_SRCS)) $(APP_BOOT_OBJS)
DEPS    := $(FW_OBJS:.o=.d)

ELF := $(BUILD_DIR)/stm32f405_programmer.elf
BIN := $(BUILD_DIR)/stm32f405_programmer.bin
HEX := $(BUILD_DIR)/stm32f405_programmer.hex
UPD := $(BUILD_DIR)/firmware.upd

HOST_TEST_BIN  := $(BUILD_DIR)/test_stm32f405_fw
HOST_TEST_SRCS := \
	src/upkg_stream.c \
	src/report_log.c \
	src/menu_fsm.c \
	src/ws2812b.c \
	tests/test_firmware.c

.PHONY: all build bootloader app upd test clean

all: build

build: bootloader app upd
	@echo "=== [$(MCU)] Bootloader Size (0x08000000, max 65536 bytes) ==="
	$(ARM_SIZE) $(BOOT_ELF)
	@echo "=== [$(MCU)] Main Application Size (0x08010000, max 983040 bytes) ==="
	$(ARM_SIZE) $(ELF)

bootloader: $(BOOT_ELF) $(BOOT_BIN) $(BOOT_HEX)

$(BOOT_CONFIG_H):
	@mkdir -p $(BUILD_DIR)
	$(MAKE) -C $(BOOT_DIR) $(BOOT_MAKE_ARGS) bootloader
	cp $(BOOT_OUT_DIR)/bootloader.elf $(BOOT_ELF)
	cp $(BOOT_OUT_DIR)/bootloader.bin $(BOOT_BIN)
	cp $(BOOT_OUT_DIR)/bootloader.hex $(BOOT_HEX)

$(BOOT_ELF) $(BOOT_BIN) $(BOOT_HEX): $(BOOT_CONFIG_H)

app: $(BOOT_CONFIG_H) $(ELF) $(BIN) $(HEX)

upd: $(UPD)

$(ELF): $(FW_OBJS) ld/stm32f405rg.ld
	@mkdir -p $(dir $@)
	$(ARM_CC) $(FW_OBJS) $(ARM_LDFLAGS) -o $@

$(BIN): $(ELF)
	$(ARM_OBJCOPY) -O binary $< $@

$(HEX): $(ELF)
	$(ARM_OBJCOPY) -O ihex $< $@

$(UPD): $(BIN) $(BOOT_DIR)/tools/pack_firmware.py
	python3 $(BOOT_DIR)/tools/pack_firmware.py $(BIN) $(UPD) $(VERSION) --mcu $(BOOT_MCU)

$(OBJ_DIR)/%.o: src/%.c $(BOOT_CONFIG_H)
	@mkdir -p $(dir $@)
	$(ARM_CC) $(ARM_CFLAGS) -c $< -o $@

$(OBJ_DIR)/boot_version.o: $(BOOT_DIR)/src/app/version.c $(BOOT_CONFIG_H)
	@mkdir -p $(dir $@)
	$(ARM_CC) $(SUBMOD_CFLAGS) -c $< -o $@

$(OBJ_DIR)/boot_status.o: $(BOOT_DIR)/src/app/boot_status.c $(BOOT_CONFIG_H)
	@mkdir -p $(dir $@)
	$(ARM_CC) $(SUBMOD_CFLAGS) -c $< -o $@

$(OBJ_DIR)/boot_state_store.o: $(BOOT_DIR)/src/state_store.c $(BOOT_CONFIG_H)
	@mkdir -p $(dir $@)
	$(ARM_CC) $(SUBMOD_CFLAGS) -c $< -o $@

$(OBJ_DIR)/boot_i2c_eeprom.o: $(BOOT_DIR)/src/i2c_eeprom.c $(BOOT_CONFIG_H)
	@mkdir -p $(dir $@)
	$(ARM_CC) $(SUBMOD_CFLAGS) -c $< -o $@

test: $(BOOT_CONFIG_H)
	@mkdir -p $(BUILD_DIR)
	$(HOST_CC) -std=c11 -Wall -Wextra -O2 -DHOST_TEST -Iinc -I$(BOOT_OUT_DIR) -I$(BOOT_DIR)/include $(HOST_TEST_SRCS) -o $(HOST_TEST_BIN)
	./$(HOST_TEST_BIN)

clean:
	rm -rf $(BUILD_DIR)
	$(MAKE) -C $(BOOT_DIR) clean

-include $(DEPS)
