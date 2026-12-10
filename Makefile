BUILD_PRX=0
DEBUG=0

PSPSDK=$(shell psp-config --pspsdk-path)
PSPDIR=$(shell psp-config --psp-prefix)

TARGET = pspalatro
OBJS = src/main.o \
       src/callbacks.o \
       src/archive.o \
       src/ini.o \
       src/audio.o \
       src/graphics.o \
       src/input.o \
       src/draw.o \
       src/game_util.o \
       src/entity_event.o \
       src/automated_events.o \
       src/game_input.o \
       src/game.o \
       src/core/rng.o \
       src/core/hands.o \
       src/core/format.o \
       src/core/shop.o \
       src/core/cashout.o \
       src/core/scoring.o \
       src/core/save.o

CFLAGS = -Wall -Wno-unused-label -G0 -Ofast
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR =
LIBS = -lpspgum -lpspgu -lpspdmac -lpsppower -lpspaudiolib -lpspaudio -lvorbisenc -lvorbisfile -lvorbis -logg -lzip -lz -lbz2 -llzma -lmbedcrypto
LDFLAGS =

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSPalatro
PSP_EBOOT_ICON = media/pspalatro_icon.png
PSP_EBOOT_PIC1 = media/pspalatro_pic.png

include $(PSPSDK)/lib/build.mak

