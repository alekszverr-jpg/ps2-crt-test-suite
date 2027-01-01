EE_BIN = PS2Grid.elf
EE_OBJS = main.o audio_test.o ui_text.o ui_font.o audsrv_irx.o freesd_irx.o
EE_LIBS = -L$(GSKIT)/lib -lgskit -ldmakit -lpad -ldebug -laudsrv -lpatches -lm
EE_INCS = -I$(GSKIT)/include -I$(GSKIT)/ee/dma/include -I$(GSKIT)/ee/gs/include
EE_WARNFLAGS = -Wall -Wextra

all: $(EE_BIN)

main.o: version.h audio_test.h ui_text.h
ui_text.o: ui_text.h version.h
ui_font.o: ui_text.h
audio_test.o: audio_test.h

audsrv_irx.c: $(PS2SDK)/iop/irx/audsrv.irx
	$(PS2SDK)/bin/bin2c $< $@ audsrv_irx

freesd_irx.c: $(PS2SDK)/iop/irx/freesd.irx
	$(PS2SDK)/bin/bin2c $< $@ freesd_irx

clean:
	rm -f $(EE_BIN) $(EE_OBJS) audsrv_irx.c freesd_irx.c

include $(PS2SDK)/samples/Makefile.pref
include $(PS2SDK)/samples/Makefile.eeglobal
