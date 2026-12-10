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
       src/draw_ui.o \
       src/game_util.o \
       src/entity_event.o \
       src/automated_events.o \
       src/game_input.o \
       src/game.o \
       src/menu.o \
       src/save_utility.o \
       media/pspalatro_icon.o \
       media/pspalatro_pic.o \
       src/core/rng.o \
       src/core/hands.o \
       src/core/format.o \
       src/core/shop.o \
       src/core/cashout.o \
       src/core/scoring.o \
       src/core/spectral.o \
       src/core/jokers.o \
       src/core/blinds.o \
       src/core/vouchers.o \
       src/core/tags.o \
       src/core/decks.o \
       src/core/stakes.o \
       src/core/save.o \
       src/core/save_pack.o \
       src/core/audio_mix.o \
       src/core/flow.o \
       src/core/profile.o \
       src/core/texcache.o \
       src/core/challenges.o

# Shown on the boot screen. The build is reproducible (no __DATE__, fixed /work path in Docker):
# scripts/build_hash.sh builds twice and checks both EBOOT.PBP give one sha256.
VERSION = 0.19.0
CFLAGS = -Wall -Wno-unused-label -G0 -Ofast -DPSPALATRO_VERSION=\"$(VERSION)\"
ifeq ($(DEBUG),1)
CFLAGS += -DDEBUG
endif
ifeq ($(AUTOPLAY),1)
CFLAGS += -DAUTOPLAY
endif
ifeq ($(AUTOTEST),1)
CFLAGS += -DAUTOTEST
OBJS += src/selftest.o
endif
CXXFLAGS = $(CFLAGS) -fno-exceptions -fno-rtti
ASFLAGS = $(CFLAGS)

LIBDIR =
LIBS = -lpspgum -lpspgu -lpspdmac -lpsppower -lpspaudiolib -lpspaudio -lpsputility -lvorbisenc -lvorbisfile -lvorbis -logg -lzip -lz -lbz2 -llzma -lmbedcrypto
LDFLAGS =

EXTRA_TARGETS = EBOOT.PBP
PSP_EBOOT_TITLE = PSPalatro
PSP_EBOOT_ICON = media/pspalatro_icon.png
PSP_EBOOT_PIC1 = media/pspalatro_pic.png

include $(PSPSDK)/lib/build.mak

media/pspalatro_icon.o: media/pspalatro_icon.png
	psp-ld -r -b binary $< -o $@

media/pspalatro_pic.o: media/pspalatro_pic.png
	psp-ld -r -b binary $< -o $@

