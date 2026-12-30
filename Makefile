include $(DEVKITPRO)/libnx/switch_rules
ARCH := -march=armv8-a+crc+crypto -mtune=cortex-a57 -mtp=soft -fPIE
CFLAGS := -O2 -Wall $(ARCH) -D__SWITCH__ -I$(DEVKITPRO)/libnx/include -I$(DEVKITPRO)/portlibs/switch/include

multitool-nx.nro: multitool-nx.elf multitool-nx.nacp
	elf2nro $< $@ --nacp=multitool-nx.nacp --icon=icon.jpg

multitool-nx.elf: main.c
	$(CC) $(CFLAGS) main.c -specs=$(DEVKITPRO)/libnx/switch.specs -L$(DEVKITPRO)/libnx/lib -L$(DEVKITPRO)/portlibs/switch/lib -lminizip $(shell $(DEVKITPRO)/portlibs/switch/bin/curl-config --libs) -lz -lnx -o $@

multitool-nx.nacp:
	nacptool --create "MultiTool-NX" "pineapplzz & Claude" "0.3" $@
