# SPDX-License-Identifier: AGPL-3.0-or-later
# LMW-Synth: every build in one place (Spec S2.6). Only calls CMake and scripts/; `make help` lists the targets.
# CI keeps its own CMake steps (.github/workflows/build.yml).

JOBS      ?= 2                                  # this host: at most 2 parallel jobs; e.g. make JOBS=8
BUILD     ?= build                              # native build and ctest
HOSTBUILD ?= build-host                         # the VST3 host test (T-S9.2-host)
U24       ?= build-u24                          # Ubuntu 24 binaries (made in a container)
DISPLAY_N ?= :141                               # Xvfb display for `make host`
SCRATCH   ?= /tmp/software-synth-LMW            # scratch HOME for `make host`
SOCK      ?=                                    # 9P socket of a running standalone, for `make modules-doc`

# strip the comments' trailing blanks from the values above
JOBS := $(strip $(JOBS))
BUILD := $(strip $(BUILD))
HOSTBUILD := $(strip $(HOSTBUILD))
U24 := $(strip $(U24))
DISPLAY_N := $(strip $(DISPLAY_N))
SCRATCH := $(strip $(SCRATCH))
SOCK := $(strip $(SOCK))

CMAKE_CONFIGURE = cmake -S . -B $(1) -G Ninja -DCMAKE_BUILD_TYPE=Release

.PHONY: all build test host pictures u24 deb format modules-doc prepare help clean distclean

all: build

help:
	@echo "make [target] [JOBS=$(JOBS)]"
	@echo "  build        native build in $(BUILD)/ (default; configured first when missing)"
	@echo "  test         build, then ctest (all but the host test)"
	@echo "  host         build $(HOSTBUILD)/ and run the host test on Xvfb $(DISPLAY_N)"
	@echo "  pictures     scripts/pictures.sh (docs/images; LMW_PICTURES_ONLY=modules for the module ones)"
	@echo "  u24          Ubuntu 24 binaries in a container -> $(U24)/"
	@echo "  deb          .deb from $(U24)/, tested in containers (scripts/build-deb.sh --no-build --test)"
	@echo "  format       clang-format -i on the changed .cpp / .h files"
	@echo "  modules-doc  module reference tables (SOCK=<9P address of a running standalone> fetches first)"
	@echo "  prepare      list missing build dependencies (scripts/prepare.sh)"
	@echo "  clean        remove build outputs; configuration and downloaded JUCE kept"
	@echo "  distclean    remove $(BUILD)/, $(HOSTBUILD)/ and $(U24)/ completely"

$(BUILD)/CMakeCache.txt:
	$(call CMAKE_CONFIGURE,$(BUILD))

$(HOSTBUILD)/CMakeCache.txt:
	$(call CMAKE_CONFIGURE,$(HOSTBUILD))

build: $(BUILD)/CMakeCache.txt
	cmake --build $(BUILD) -j$(JOBS)

test: build
	cd $(BUILD) && ctest -j$(JOBS) -E T-S9.2-host --output-on-failure

host: $(HOSTBUILD)/CMakeCache.txt
	cmake --build $(HOSTBUILD) -j$(JOBS)
	mkdir -p $(SCRATCH)/home
	Xvfb $(DISPLAY_N) -screen 0 1920x1080x24 >/dev/null 2>&1 & xp=$$!; sleep 2; \
	HOME=$(SCRATCH)/home XDG_RUNTIME_DIR=/run/user/$$(id -u) DISPLAY=$(DISPLAY_N) \
	  $(HOSTBUILD)/LMWHostTest_artefacts/Release/LMWHostTest $(HOSTBUILD)/LMWSynth_artefacts/Release/VST3/LMW-Synth.vst3; \
	rc=$$?; kill $$xp; rm -rf $(SCRATCH)/home; exit $$rc

pictures: build
	LMW_PICTURES_DISPLAY=$(DISPLAY_N) scripts/pictures.sh $(BUILD)

u24:
	scripts/build-ubuntu24.sh

deb:
	scripts/build-deb.sh --no-build --test

format:
	@files=$$( { git diff --name-only HEAD; git ls-files --others --exclude-standard; } | grep -E '\.(cpp|h)$$' | sort -u); \
	if [ -n "$$files" ]; then echo "clang-format -i $$files"; clang-format -i $$files; else echo "nothing changed"; fi

modules-doc: build
	@if [ -n "$(SOCK)" ]; then scripts/modules-doc.py fetch $(BUILD)/lmw9p "$(SOCK)"; fi
	scripts/modules-doc.py write

prepare:
	scripts/prepare.sh

clean:
	@for d in $(BUILD) $(HOSTBUILD); do \
	  if [ -f $$d/CMakeCache.txt ]; then echo "cmake --build $$d --target clean"; cmake --build $$d --target clean; fi; \
	done
	rm -rf $(U24)    # only its outputs: the container keeps its own build cache

distclean:
	rm -rf $(BUILD) $(HOSTBUILD) $(U24)
