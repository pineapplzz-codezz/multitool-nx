include $(DEVKITPRO)/libnx/switch_rules
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS := -O2 -Wall $(ARCH) -D__SWITCH__ -I$(DEVKITPRO)/libnx/include

multitool.nro: multitool.elf multitool.nacp
	elf2nro $< $@ --nacp=multitool.nacp --icon=icon.jpg

multitool.elf: main.c
	$(CC) $(CFLAGS) main.c -specs=$(DEVKITPRO)/libnx/switch.specs -L$(DEVKITPRO)/libnx/lib -lnx -o $@

multitool.nacp:
	nacptool --create "MultiTool" "pineapplzz & Claude" "0.1" $@
