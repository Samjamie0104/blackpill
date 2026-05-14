TARGET = blackpill

CC      = arm-none-eabi-gcc
OBJCOPY = arm-none-eabi-objcopy

CFLAGS  = -mcpu=cortex-m4 -mthumb -mfpu=fpv4-sp-d16 -mfloat-abi=hard
CFLAGS += -O0 -g -Wall
CFLAGS += -nostdlib -nostartfiles -ffreestanding
CFLAGS += -Isrc
CFLAGS += -Isrc/tinyusb
CFLAGS += -DCFG_TUSB_MCU=OPT_MCU_STM32F4
CFLAGS += -DBOARD_TUD_RHPORT=0
CFLAGS += -u printf_float
CFLAGS += -Isrc/cmsis
CFLAGS += -DSTM32F411xE

LDFLAGS = -T linker.ld -nostdlib -lgcc 

SRCS  = src/main.c
SRCS += src/startup.c
SRCS += src/uart.c
SRCS += src/i2c.c
SRCS += src/ssd1306.c
SRCS += src/clock.c
SRCS += src/systick.c
SRCS += src/usb_descriptors.c
SRCS += src/tinyusb/tusb.c
SRCS += src/tinyusb/device/usbd.c
SRCS += src/tinyusb/device/usbd_control.c
SRCS += src/tinyusb/cdc_device.c
SRCS += src/tinyusb/dcd_dwc2.c
SRCS += src/tinyusb/dwc2_common.c
SRCS += src/tinyusb/common/tusb_fifo.c
SRCS += src/handlers.c
SRCS += src/crypto.c

OBJS = $(SRCS:.c=.o)

all: $(TARGET).elf $(TARGET).bin

%.o: %.c
	$(CC) $(CFLAGS) -c $< -o $@

$(TARGET).elf: $(OBJS)
	$(CC) $(CFLAGS) $(LDFLAGS) $(OBJS) -lgcc -lc -o $@

$(TARGET).bin: $(TARGET).elf
	$(OBJCOPY) -O binary $< $@

clean:
	rm -f $(OBJS) $(TARGET).elf $(TARGET).bin