PACKAGES = $(shell sed -n 's/.*members: \[\(.*\)\].*/\1/p' workspace.blood | tr -d '",')
SOURCES = $(shell find $(PACKAGES) -name .blood -prune -o -type f -print) workspace.blood
NDK ?= $(HOME)/.local/opt/android-sdk/ndk/29.0.14206865
LLVM = $(NDK)/toolchains/llvm/prebuilt/linux-x86_64/bin
BLOOD ?= $(HOME)/.blood/bin/blood
export BLOOD_CC ?= $(LLVM)/clang
export BLOOD_NO_RELR = 1
export BLOOD_WASM_LD ?= $(LLVM)/wasm-ld
BUNDLE = build/House\ Planner\ Sim.app/Contents
STAGE = build/web/stage

.PHONY: all desktop linux mac run-mac web android shaders
all: build/house-planner

build/house-planner: $(SOURCES)
	mkdir -p build
	$(BLOOD) build app.main -o $@

shaders:
	NDK="$(NDK)" PATH="$(dir $(BLOOD)):$$PATH" sh vulkan/shaders/build.sh

build/icons: $(SOURCES)
	mkdir -p build
	$(BLOOD) build icons.main -o $@

build/in.kubre.houseplanner.png: build/icons
	build/icons whole "$@"

desktop: all build/in.kubre.houseplanner.png
	printf '%s\n' '[Desktop Entry]' 'Type=Application' 'Name=House Planner Sim' \
		'Exec="$(CURDIR)/build/house-planner"' 'Icon=$(CURDIR)/build/in.kubre.houseplanner.png' \
		'StartupWMClass=in.kubre.houseplanner' 'Categories=Graphics;3DGraphics;Engineering;' > build/in.kubre.houseplanner.desktop

linux: build/house-planner build/in.kubre.houseplanner.png
	sh linux/package.sh build/house-planner build/in.kubre.houseplanner.png build/linux

mac: $(BUNDLE)/MacOS/HousePlanner $(BUNDLE)/Info.plist $(BUNDLE)/Resources/HousePlanner.icns

$(BUNDLE)/MacOS/HousePlanner: $(SOURCES)
	mkdir -p $(BUNDLE)/MacOS
	CLANG="$(BLOOD_CC)" ZIG_LIB="$(dir $(realpath $(shell command -v zig)))lib" BLOOD_CC="$(CURDIR)/window/mac/link.sh" \
		$(BLOOD) build app.main --target macos-arm64 -o "$@"

$(BUNDLE)/Info.plist: Info.plist
	mkdir -p $(BUNDLE)
	cp Info.plist "$@"

$(BUNDLE)/Resources/HousePlanner.icns: build/icons
	mkdir -p $(BUNDLE)/Resources
	build/icons mac "$@"

run-mac: mac
	rsync -rltpc "build/House Planner Sim.app" mac:Documents/house-planner/
	ssh mac 'set -e; app="$$HOME/Documents/house-planner/House Planner Sim.app"; \
		plutil -lint "$$app/Contents/Info.plist"; touch "$$app"; \
		/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister -f "$$app"; \
		for pid in $$(pgrep -x HousePlanner); do \
			if ps -p "$$pid" -o command= | grep -Fq "$$app/Contents/MacOS/HousePlanner"; then kill -TERM "$$pid"; while kill -0 "$$pid" 2>/dev/null; do sleep 0.1; done; fi; \
		done; open "$$app"'

web: build/web/index.html

build/web/index.html: $(SOURCES) build/in.kubre.houseplanner.png
	mkdir -p $(STAGE)
	rsync -a --exclude .blood --exclude crew.blood $(PACKAGES) workspace.blood $(STAGE)/
	cp light/crew.web $(STAGE)/light/crew.blood
	cp canvas/crew.web $(STAGE)/canvas/crew.blood
	cd $(STAGE) && $(BLOOD) build web --target wasm32-unknown-unknown --emit cdylib -o ../program.wasm
	$(BLOOD) build webpage.main -o build/web/webpage
	build/web/webpage web build/web/program.wasm build/in.kubre.houseplanner.png $@

android: build/android/HousePlannerSim.apk

build/android/HousePlannerSim.apk: $(SOURCES)
	PATH="$(dir $(BLOOD)):$$PATH" ANDROID_NDK_HOME="$(NDK)" sh phone/package.sh build/android

.PHONY: windows
windows: build/windows/HousePlannerSim.exe

build/windows/HousePlannerSim.exe: $(SOURCES) build/icons
	mkdir -p build/windows build/windows-link
	build/icons windows build/windows-link/HousePlanner.ico
	install -m 755 window/windows/link.sh build/windows-link/link.sh
	CLANG="$(BLOOD_CC)" BLOOD_CC="$(CURDIR)/build/windows-link/link.sh" \
		$(BLOOD) build app.main --target windows-x64 -o "$@"
