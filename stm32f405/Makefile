# STM32F4 Bare-Metal Firmware, SD-Card Auto-Updater Bootloader & Host Unit Tests
# Supported MCU targets (all 1024 KB Flash: 64 KB Bootloader + 960 KB App):
#   make MCU=f405rg build   (default: STM32F405RGT6, chip_id 0x00000413)
#   make MCU=f407vg build   (STM32F407VGT6,          chip_id 0x00000413)
#   make MCU=f429vg build   (STM32F429VGT6,          chip_id 0x00000419)

ARM_CC      := arm-none-eabi-gcc
ARM_OBJCOPY := arm-none-eabi-objcopy
ARM_SIZE    := arm-none-eabi-size
HOST_CC     := gcc

MCU         ?= f405rg
VERSION     ?= 1.0.0

ifeq ($(MCU),f429vg)
  MCU_DEFINE  := -DTARGET_F429VG
  CHIP_ID_HEX := 0x00000419
else ifeq ($(MCU),f407vg)
  MCU_DEFINE  := -DTARGET_F407VG
  CHIP_ID_HEX := 0x00000413
else ifeq ($(MCU),f405rg)
  MCU_DEFINE  := -DTARGET_F405RG
  CHIP_ID_HEX := 0x00000413
else
  $(error Unsupported MCU '$(MCU)'. Use MCU=f405rg, MCU=f407vg, or MCU=f429vg)
endif

BUILD_DIR   := build
OBJ_DIR     := $(BUILD_DIR)/arm_obj
BOOT_OBJ    := $(BUILD_DIR)/boot_obj

MCU_FLAGS   := -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
ARM_CFLAGS  := $(MCU_FLAGS) -std=c11 -Wall -Wextra -Wpedantic -O2 -g $(MCU_DEFINE) \
               -ffunction-sections -fdata-sections -Iinc -Ibootloader/inc -MMD -MP
ARM_LDFLAGS := $(MCU_FLAGS) -Tld/stm32f405rg.ld -Wl,--gc-sections \
               -Wl,-Map=$(BUILD_DIR)/stm32f405_programmer.map --specs=nano.specs --specs=nosys.specs

BOOT_CFLAGS  := $(MCU_FLAGS) -std=c11 -Os -g3 $(MCU_DEFINE) -Ibootloader/inc \
                -ffunction-sections -fdata-sections -fno-builtin \
                -Wall -Wextra -Werror -MMD -MP
BOOT_LDFLAGS := $(MCU_FLAGS) -nostartfiles -nostdlib -Tbootloader/ld/stm32f4_boot.ld \
                -Wl,--gc-sections -Wl,-Map=$(BUILD_DIR)/bootloader.map

# --- Bootloader (64 KB @ 0x08000000, Sectors 0..3) ---
BOOT_SRCS := \
	bootloader/src/startup.c \
	bootloader/src/clock.c \
	bootloader/src/led_tim6.c \
	bootloader/src/i2c_eeprom.c \
	bootloader/src/sdio_sd.c \
	bootloader/src/fat32_ro.c \
	bootloader/src/flash_ops.c \
	bootloader/src/main.c

BOOT_OBJS := $(patsubst bootloader/src/%.c,$(BOOT_OBJ)/%.o,$(BOOT_SRCS))
BOOT_ELF  := $(BUILD_DIR)/bootloader.elf
BOOT_BIN  := $(BUILD_DIR)/bootloader.bin
BOOT_HEX  := $(BUILD_DIR)/bootloader.hex

# --- Main Application (960 KB @ 0x08010000, Sectors 4..11, .app_header @ 0x08010200) ---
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

APP_BOOT_SRCS := \
	bootloader/src/version.c \
	bootloader/src/boot_status.c \
	bootloader/src/i2c_eeprom.c

FW_OBJS := $(patsubst src/%.c,$(OBJ_DIR)/%.o,$(FW_SRCS)) \
           $(patsubst bootloader/src/%.c,$(OBJ_DIR)/boot_%.o,$(APP_BOOT_SRCS))
DEPS    := $(FW_OBJS:.o=.d) $(BOOT_OBJS:.o=.d)

ELF := $(BUILD_DIR)/stm32f405_programmer.elf
BIN := $(BUILD_DIR)/stm32f405_programmer.bin
HEX := $(BUILD_DIR)/stm32f405_programmer.hex
UPD := $(BUILD_DIR)/firmware.upd

HOST_TEST_BIN := $(BUILD_DIR)/test_stm32f405_fw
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

app: $(ELF) $(BIN) $(HEX)

upd: $(UPD)

$(BOOT_ELF): $(BOOT_OBJS) bootloader/ld/stm32f4_boot.ld
	@mkdir -p $(dir $@)
	$(ARM_CC) $(BOOT_OBJS) $(BOOT_LDFLAGS) -lgcc -o $@

$(BOOT_BIN): $(BOOT_ELF)
	$(ARM_OBJCOPY) -O binary $< $@

$(BOOT_HEX): $(BOOT_ELF)
	$(ARM_OBJCOPY) -O ihex $< $@

$(BOOT_OBJ)/%.o: bootloader/src/%.c
	@mkdir -p $(dir $@)
	$(ARM_CC) $(BOOT_CFLAGS) -c $< -o $@

$(ELF): $(FW_OBJS) ld/stm32f405rg.ld
	@mkdir -p $(dir $@)
	$(ARM_CC) $(FW_OBJS) $(ARM_LDFLAGS) -o $@

$(BIN): $(ELF)
	$(ARM_OBJCOPY) -O binary $< $@

$(HEX): $(ELF)
	$(ARM_OBJCOPY) -O ihex $< $@

$(UPD): $(BIN) bootloader/pack_firmware.py
	python3 bootloader/pack_firmware.py $(BIN) $(UPD) $(VERSION) $(CHIP_ID_HEX)

$(OBJ_DIR)/%.o: src/%.c
	@mkdir -p $(dir $@)
	$(ARM_CC) $(ARM_CFLAGS) -c $< -o $@

$(OBJ_DIR)/boot_%.o: bootloader/src/%.c
	@mkdir -p $(dir $@)
	$(ARM_CC) $(ARM_CFLAGS) -c $< -o $@

test:
	@mkdir -p $(BUILD_DIR)
	$(HOST_CC) -std=c11 -Wall -Wextra -Wpedantic -O2 -DHOST_TEST -Iinc -Ibootloader/inc $(HOST_TEST_SRCS) -o $(HOST_TEST_BIN)
	./$(HOST_TEST_BIN)

clean:
	rm -rf $(BUILD_DIR)

-include $(DEPS)
