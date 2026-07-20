CXX ?= g++
THREAD_FLAGS ?= -pthread
CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2
CXXFLAGS += $(THREAD_FLAGS)
CPPFLAGS ?=
CPPFLAGS += -Iinc
LDFLAGS ?=
LDFLAGS += $(THREAD_FLAGS)
STRIP ?= strip

TARGET := raspi-dmx-node
SRC := $(sort $(wildcard src/*.cpp))
HEADERS := $(sort $(wildcard inc/raspi_dmx/*.hpp))
OBJ := $(patsubst src/%.cpp,build/local/%.o,$(SRC))

RASPI_HOST ?= raspi-dmx
RASPI_IP ?= $(shell sh scripts/wsl/resolve-raspi-ip.sh $(RASPI_HOST) 2>/dev/null)
RASPI_NET ?= 192.168.137.0/24
RASPI_PORT ?= 22
RASPI_USER ?= root
RASPI_PATH ?= /root/raspi-dmx-node
OLD_RASPI_PATH ?= /root/raspi-dmx-dummy
WSL_GATEWAY ?= $(or $(shell ip route 2>/dev/null | sed -n 's/default via \([^ ]*\).*/\1/p' | head -n1),172.31.64.1)
WSL_FORWARD_PORT ?= 2222
WIN_SSH ?= /mnt/c/Windows/System32/OpenSSH/ssh.exe
WIN_SCP ?= /mnt/c/Windows/System32/OpenSSH/scp.exe

PI1_TOOLCHAIN_DIR ?= $(abspath tools/musl-cross-make/output)
PI1_PREFIX ?= $(PI1_TOOLCHAIN_DIR)/bin/arm-linux-musleabihf-
PI1_CXX := $(PI1_PREFIX)g++
PI1_STRIP := $(PI1_PREFIX)strip
PI1_CXXFLAGS ?= -std=c++17 -Wall -Wextra -Wpedantic -O2 -mcpu=arm1176jzf-s -mfpu=vfp -mfloat-abi=hard
PI1_CXXFLAGS += $(THREAD_FLAGS)
PI1_LDFLAGS ?= -static
PI1_TARGET := build/pi1/$(TARGET)
PI1_OBJ := $(patsubst src/%.cpp,build/pi1/%.o,$(SRC))

.PHONY: all clean pi1 toolchain-pi1 compile-commands setup-wsl-route setup-wsl-dns deploy deploy-win deploy-forward run-remote run-remote-win run-forward restart-forward stop-remote stop-remote-win stop-forward

all: $(TARGET)

$(TARGET): $(OBJ)
	$(CXX) $(LDFLAGS) -o $@ $^

build/local/%.o: src/%.cpp $(HEADERS) Makefile
	mkdir -p $(dir $@)
	$(CXX) $(CPPFLAGS) $(CXXFLAGS) -c -o $@ $<

pi1: $(PI1_TARGET)

$(PI1_TARGET): $(PI1_OBJ)
	$(PI1_CXX) $(LDFLAGS) $(PI1_LDFLAGS) -o $@ $^
	$(PI1_STRIP) $@

build/pi1/%.o: src/%.cpp $(HEADERS) Makefile
	mkdir -p $(dir $@)
	$(PI1_CXX) $(CPPFLAGS) $(PI1_CXXFLAGS) -c -o $@ $<

toolchain-pi1:
	$(MAKE) -C tools/musl-cross-make TARGET=arm-linux-musleabihf OUTPUT=$(PI1_TOOLCHAIN_DIR) GCC_CONFIG+='--with-arch=armv6 --with-fpu=vfp --with-float=hard --with-mode=arm'
	$(MAKE) -C tools/musl-cross-make TARGET=arm-linux-musleabihf OUTPUT=$(PI1_TOOLCHAIN_DIR) install

compile-commands: compile_commands.json

compile_commands.json: Makefile $(SRC) $(HEADERS)
	printf '[\n' > $@
	first=1; \
	for src in $(SRC); do \
		obj="build/pi1/$$(basename "$$src" .cpp).o"; \
		if [ $$first -eq 0 ]; then printf ',\n' >> $@; fi; \
		first=0; \
		printf '  {\n    "directory": "%s",\n    "file": "%s/%s",\n    "command": "%s %s %s -c -o %s %s/%s"\n  }' \
			"$(CURDIR)" \
			"$(CURDIR)" "$$src" \
			"$(PI1_CXX)" \
			"$(CPPFLAGS)" \
			"$(PI1_CXXFLAGS)" \
			"$$obj" \
			"$(CURDIR)" "$$src" >> $@; \
	done
	printf '\n]\n' >> $@

setup-wsl-route:
	RASPI_NAME=$(RASPI_HOST) RASPI_NET=$(RASPI_NET) WSL_GATEWAY=$(WSL_GATEWAY) sh scripts/wsl/setup-raspi-route.sh $(RASPI_IP)

setup-wsl-dns:
	ICS_DNS=192.168.137.1 SEARCH_DOMAIN=mshome.net sh scripts/wsl/setup-raspi-dns.sh

deploy: pi1
	scp -P $(RASPI_PORT) $(PI1_TARGET) $(RASPI_USER)@$(RASPI_HOST):$(RASPI_PATH)

deploy-win: pi1
	$(WIN_SCP) -P $(RASPI_PORT) "$$(wslpath -w $(PI1_TARGET))" $(RASPI_USER)@$(RASPI_HOST):$(RASPI_PATH)

deploy-forward:
	$(MAKE) deploy RASPI_HOST=$(WSL_GATEWAY) RASPI_PORT=$(WSL_FORWARD_PORT)

run-remote:
	ssh -p $(RASPI_PORT) -t $(RASPI_USER)@$(RASPI_HOST) 'chmod +x $(RASPI_PATH) && $(RASPI_PATH)'

run-remote-win:
	$(WIN_SSH) -p $(RASPI_PORT) -t $(RASPI_USER)@$(RASPI_HOST) "chmod +x $(RASPI_PATH) && $(RASPI_PATH)"

run-forward:
	$(MAKE) run-remote RASPI_HOST=$(WSL_GATEWAY) RASPI_PORT=$(WSL_FORWARD_PORT)

restart-forward: deploy-forward
	$(MAKE) stop-forward
	$(MAKE) run-forward

stop-remote:
	ssh -p $(RASPI_PORT) $(RASPI_USER)@$(RASPI_HOST) 'pkill -f $(RASPI_PATH) || true; pkill -f $(OLD_RASPI_PATH) || true'

stop-remote-win:
	$(WIN_SSH) -p $(RASPI_PORT) $(RASPI_USER)@$(RASPI_HOST) "pkill -f $(RASPI_PATH) || true; pkill -f $(OLD_RASPI_PATH) || true"

stop-forward:
	$(MAKE) stop-remote RASPI_HOST=$(WSL_GATEWAY) RASPI_PORT=$(WSL_FORWARD_PORT)

clean:
	rm -f $(TARGET)
	rm -rf build
