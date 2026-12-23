PACKAGES = $(shell sed -n 's/.*members: \[\(.*\)\].*/\1/p' workspace.blood | tr -d '",')
SOURCES = $(shell find $(PACKAGES) -name .blood -prune -o -type f -print) workspace.blood
NDK ?= $(HOME)/.local/opt/android-sdk/ndk/29.0.14206865
LLVM = $(NDK)/toolchains/llvm/prebuilt/linux-x86_64/bin
BLOOD ?= $(HOME)/.blood/bin/blood
export BLOOD_CC ?= $(LLVM)/clang
export BLOOD_WASM_LD ?= $(LLVM)/wasm-ld
BUNDLE = build/House\ Planner.app/Contents
STAGE = build/web/stage

.PHONY: all desktop mac run-mac web android
all: build/house-planner

build/house-planner: $(SOURCES)
	mkdir -p build
	$(BLOOD) build app.main -o $@

build/icons: $(SOURCES)
	mkdir -p build
	$(BLOOD) build icons.main -o $@

build/in.kubre.houseplanner.png: build/icons
	build/icons whole "$@"

desktop: all build/in.kubre.houseplanner.png
	printf '%s\n' '[Desktop Entry]' 'Type=Application' 'Name=House Planner' \
		'Exec="$(CURDIR)/build/house-planner"' 'Icon=$(CURDIR)/build/in.kubre.houseplanner.png' \
		'StartupWMClass=in.kubre.houseplanner' 'Categories=Graphics;3DGraphics;Engineering;' > build/in.kubre.houseplanner.desktop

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
	rsync -rltpc "build/House Planner.app" mac:Documents/house-planner/
	ssh mac 'set -e; app="$$HOME/Documents/house-planner/House Planner.app"; \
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
	cd $(STAGE) && $(BLOOD) build web --target wasm32-unknown-unknown --emit cdylib -o ../program.wasm
	gzip -9 -c build/web/program.wasm | base64 > build/web/program.txt
	base64 build/in.kubre.houseplanner.png > build/web/icon.txt
	sed -e '/^WINDOW$$/{r window/web/window.js' -e 'd}' -e '/^HELPERS$$/{r web/helpers.js' -e 'd}' \
		-e '/^PROGRAM$$/{r build/web/program.txt' -e 'd}' -e '/^ICON$$/{r build/web/icon.txt' -e 'd}' web/index.html > $@

android: build/android/HousePlanner.apk

build/android/HousePlanner.apk: $(SOURCES)
	PATH="$(dir $(BLOOD)):$$PATH" ANDROID_NDK_HOME="$(NDK)" sh phone/package.sh build/android
