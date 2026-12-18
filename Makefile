PROJECT := STM32F103_USART_Bootloader
BUILD := build
TARGET := $(BUILD)/$(PROJECT)

CC ?= arm-none-eabi-gcc
OBJCOPY ?= arm-none-eabi-objcopy
SIZE ?= arm-none-eabi-size
PYTHON ?= python3

CPUFLAGS := -mcpu=cortex-m3 -mthumb -mfloat-abi=soft
WARNFLAGS := -Wall -Wextra
CFLAGS := $(CPUFLAGS) -std=gnu11 -Os -ffunction-sections -fdata-sections \
          $(WARNFLAGS) -DUSE_HAL_DRIVER -DSTM32F103xB \
          -ICore/Inc -IDrivers/STM32F1xx_HAL_Driver/Inc \
          -IDrivers/STM32F1xx_HAL_Driver/Inc/Legacy \
          -IDrivers/CMSIS/Device/ST/STM32F1xx/Include \
          -IDrivers/CMSIS/Include
ASFLAGS := $(CPUFLAGS) -x assembler-with-cpp \
           -IDrivers/CMSIS/Device/ST/STM32F1xx/Include \
           -IDrivers/CMSIS/Include
LDFLAGS := $(CPUFLAGS) -TSTM32F103C8TX_FLASH.ld \
           --specs=nosys.specs --specs=nano.specs \
           -Wl,--gc-sections -Wl,-Map=$(TARGET).map
LDLIBS := -Wl,--start-group -lc -lm -lgcc -Wl,--end-group

C_SOURCES := $(wildcard Core/Src/*.c) \
             $(wildcard Drivers/STM32F1xx_HAL_Driver/Src/*.c)
ASM_SOURCES := $(wildcard Core/Startup/*.s)
C_OBJECTS := $(patsubst %.c,$(BUILD)/%.o,$(C_SOURCES))
ASM_OBJECTS := $(patsubst %.s,$(BUILD)/%.o,$(ASM_SOURCES))
OBJECTS := $(C_OBJECTS) $(ASM_OBJECTS)

.PHONY: all clean host-tests

all: $(TARGET).bin check-size

$(TARGET).elf: $(OBJECTS)
	@mkdir -p $(dir $@)
	$(CC) $(OBJECTS) $(LDFLAGS) $(LDLIBS) -o $@
	$(SIZE) $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/%.o: %.s
	@mkdir -p $(dir $@)
	$(CC) $(ASFLAGS) -MMD -MP -c $< -o $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

check-size: $(TARGET).bin
	$(PYTHON) -c "from pathlib import Path; p=Path('$(TARGET).bin'); n=p.stat().st_size; assert n <= 16384, f'bootloader is {n} bytes; limit is 16384'; print(f'bootloader size: {n} bytes / 16384 bytes')"

host-tests:
	$(MAKE) -C Tools/host_tests test

clean:
	rm -rf $(BUILD)

-include $(OBJECTS:.o=.d)
