# Builds the baseq2 game library (game<cpu>.so / game<cpu>.dll).
#
# Override defaults in the file named ".config" in the same directory as this
# Makefile, or on the command line (eg "make CC=clang").
#
# Sources live in src/ and shared/ (shared.c and m_flash.c come from q2pro's
# src/shared/). Everything the build produces (objects,
# dependency files and the library) goes in build-<cpu>/ (eg build-x86_64), so
# "make clean" just removes that directory.
#
# For verbose output, to see the exact command used for each step, define the
# "V" variable. Example: $ make V=1
#
# Options (set in .config or on the command line):
#   NO_ZLIB=1         build without zlib (savegames are not compressed)
#   CONFIG_WINDOWS=1  cross-compile a Windows DLL with MinGW
#   DEBUG=1           build with -O0 and USE_DEBUG
#   NEW_GAME_API=1    use q2pro's new game API (big maps support; needs a
#                     q2pro server). Default is the original API version 3.

-include .config

ifndef CPU
    CPU := $(shell uname -m | sed -e s/i.86/i386/ -e s/amd64/x86_64/ -e s/sun4u/sparc64/ -e s/aarch64/arm64/ -e s/armv7l/arm/ -e s/sa110/arm/ -e s/alpha/axp/)
endif

CC ?= gcc
STRIP ?= strip
RM ?= rm -f

CFLAGS ?= -O2 -g
override CFLAGS += -std=gnu11 -D_GNU_SOURCE -Wall -fno-strict-aliasing -fvisibility=hidden -MMD
override CFLAGS += -I. -Isrc
# What q2pro's meson-generated config.h provides for the game library with
# default options: protocol extensions are always on, the new API is opt-in.
override CFLAGS += -DUSE_PROTOCOL_EXTENSIONS=1
override CFLAGS += -DUSE_LITTLE_ENDIAN='(__BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__)'
override CFLAGS += -DUSE_BIG_ENDIAN='(__BYTE_ORDER__ == __ORDER_BIG_ENDIAN__)'
LDFLAGS ?=
override LDFLAGS += -shared
LIBS ?=

ifdef DEBUG
    override CFLAGS += -O0 -DUSE_DEBUG=1
endif

ifdef NEW_GAME_API
    override CFLAGS += -DUSE_NEW_GAME_API=1
endif

ifdef CONFIG_WINDOWS
    CC = i686-w64-mingw32-gcc
    STRIP = i686-w64-mingw32-strip
    CPU := x86
    EXT := dll
    override LDFLAGS += -static-libgcc -Wl,--nxcompat,--dynamicbase
else ifeq ($(shell uname -s),Darwin)
    EXT := dylib
    override CFLAGS += -fPIC
else
    EXT := so
    override CFLAGS += -fPIC
    override LIBS += -lm
endif

# MinGW has no zlib of its own, so Windows builds link the static copy bundled
# in deps/<cpu>/zlib (see deps/<cpu>/versions). Other platforms use the
# system's zlib.
ifndef NO_ZLIB
    override CFLAGS += -DUSE_ZLIB=1
    ifdef CONFIG_WINDOWS
        override CFLAGS += -Ideps/$(CPU)/zlib/include
        override LIBS += deps/$(CPU)/zlib/lib/libz.a
    else
        override LIBS += -lz
    endif
endif

SRCDIR := src
TARGET ?= game$(CPU).$(EXT)
BUILDDIR ?= build-$(CPU)

SRCS := $(wildcard $(SRCDIR)/*.c) shared/shared.c shared/m_flash.c
OBJS := $(addprefix $(BUILDDIR)/,$(notdir $(SRCS:.c=.o)))
OUTPUT := $(BUILDDIR)/$(TARGET)

# Define V=1 to show command line.
ifdef V
    Q :=
    E := @true
else
    Q := @
    E := @echo
endif

all: $(OUTPUT)

default: all

.PHONY: all default clean strip

-include $(OBJS:.o=.d)

$(BUILDDIR):
	$(Q)mkdir -p $@

$(BUILDDIR)/%.o: $(SRCDIR)/%.c | $(BUILDDIR)
	$(E) [CC] $@
	$(Q)$(CC) -c $(CFLAGS) -o $@ $<

$(BUILDDIR)/%.o: shared/%.c | $(BUILDDIR)
	$(E) [CC] $@
	$(Q)$(CC) -c $(CFLAGS) -o $@ $<

$(OUTPUT): $(OBJS)
	$(E) [LD] $@
	$(Q)$(CC) $(LDFLAGS) -o $@ $^ $(LIBS)

clean:
	$(E) [CLEAN] $(BUILDDIR)
	$(Q)$(RM) -r $(BUILDDIR)

strip: $(OUTPUT)
	$(E) [STRIP] $(OUTPUT)
	$(Q)$(STRIP) $(OUTPUT)
