DEVKITPRO   ?= /opt/devkitpro
BUILD_DIR   ?= build_switch
NRO         := $(BUILD_DIR)/freelancer.nro
SWITCH_IP   ?= 192.168.1.110
NXLINK      := $(DEVKITPRO)/tools/bin/nxlink

.PHONY: all configure build run clean

all: build

configure:
	cmake -B $(BUILD_DIR) -DCMAKE_TOOLCHAIN_FILE=switch.cmake -G Ninja

build:
	@if [ ! -f "$(BUILD_DIR)/build.ninja" ]; then $(MAKE) configure; fi
	cmake --build $(BUILD_DIR) -j

run: build
	$(NXLINK) $(if $(SWITCH_IP),-a $(SWITCH_IP)) -s $(NRO)

clean:
	rm -rf $(BUILD_DIR)
