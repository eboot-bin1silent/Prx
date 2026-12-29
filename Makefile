# ============================================================================
#  GoldHEN PRX Makefile for OpenOrbis PS4 Toolchain + GoldHEN_Plugins_SDK
# ============================================================================
TARGET      := gta5_msg.prx
ELF         := build/gta5_msg.elf
OELF        := build/gta5_msg.oelf

TOOLCHAIN   := $(OO_PS4_TOOLCHAIN)
GH_SDK      := $(GOLDHEN_SDK)

ifeq ($(TOOLCHAIN),)
    $(error OO_PS4_TOOLCHAIN is not set! Export it before running make.)
endif

ifeq ($(GH_SDK),)
    $(error GOLDHEN_SDK is not set! Export path to GoldHEN_Plugins_SDK.)
endif

CC          := clang
CXX         := clang++
LD          := ld.lld
LIBS        := -lSceLibcInternal -lkernel -lSceSysmodule -lGoldHEN_Hook

COMMON_FLAGS := --target=x86_64-pc-freebsd12-elf -fPIC -funwind-tables -O2 \
                -isysroot $(TOOLCHAIN) -isystem $(TOOLCHAIN)/include \
                -I$(GH_SDK)/include -Isrc -D__USE_KLOG__

CFLAGS      := $(COMMON_FLAGS)
CXXFLAGS    := $(COMMON_FLAGS) -std=c++17 -fno-exceptions -fno-rtti \
               -isystem $(TOOLCHAIN)/include/c++/v1
LDFLAGS     := -m elf_x86_64 -pie --script $(TOOLCHAIN)/link.x \
               -e _init --eh-frame-hdr -L$(TOOLCHAIN)/lib -L$(GH_SDK) $(LIBS)

all: $(TARGET)

build:
	@mkdir -p build

build/main.o: src/main.cpp src/invoker.hpp src/gta5_natives.hpp | build
	$(CXX) $(CXXFLAGS) -c $< -o $@

$(TARGET): build/main.o
	$(LD) build/main.o $(GH_SDK)/build/crtprx.o -o $(ELF) $(LDFLAGS)
	$(TOOLCHAIN)/bin/linux/create-fself -in=$(ELF) -out=$(OELF) --lib=$(TARGET) --paid 0x3800000000000011
	@echo "[OK] Built $(TARGET) successfully!"

clean:
	rm -rf build $(TARGET)

.PHONY: all clean
