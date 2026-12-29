PACKAGES = $(shell sed -n 's/.*members: \[\(.*\)\].*/\1/p' workspace.blood | tr -d '",')
SOURCES = $(shell find $(PACKAGES) -name .blood -prune -o -type f -print) workspace.blood Makefile
NDK ?= $(HOME)/.local/opt/android-sdk/ndk/29.0.14206865
LLVM = $(NDK)/toolchains/llvm/prebuilt/linux-x86_64/bin
BLOOD ?= $(HOME)/.blood/bin/blood
export BLOOD_CC ?= $(LLVM)/clang
export BLOOD_NO_RELR = 1
export BLOOD_WASM_LD ?= $(LLVM)/wasm-ld
BUNDLE = build/House\ Planner\ Sim.app/Contents

define build_page
mkdir -p $(1)/stage
rsync -a --delete --filter='H /app/main.blood' --exclude .blood --exclude crew.blood --exclude edition.blood $(PACKAGES) workspace.blood $(1)/stage/
sed -i '/entry: "app.main"/d; /name: "metal"/d; /name: "vulkan"/d' $(1)/stage/app/package.blood
cp app/presentation.web $(1)/stage/app/presentation.blood
cp light/crew.web $(1)/stage/light/crew.blood
cp canvas/crew.web $(1)/stage/canvas/crew.blood
cp house/crew.web $(1)/stage/house/crew.blood
cp $(2) $(1)/stage/house/edition.blood
cd $(1)/stage && $(BLOOD) build web --opt 2 --target wasm32-unknown-unknown --emit cdylib -o ../program.wasm
$(BLOOD) build webpage.main -o $(1)/webpage
$(1)/webpage file web $(1)/program.wasm build/in.kubre.houseplanner.png $@
endef

.PHONY: all desktop linux mac run-mac web demo android shaders
all: build/house-planner

build/house-planner: $(SOURCES)
	mkdir -p build
	$(BLOOD) build app.main --opt 2 -o $@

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

mac: $(BUNDLE)/MacOS/HousePlanner $(BUNDLE)/Info.plist $(BUNDLE)/Resources/HousePlanner.icns $(BUNDLE)/Resources/assets/textures.pack $(BUNDLE)/Resources/assets/models.pack

$(BUNDLE)/MacOS/HousePlanner: $(SOURCES)
	mkdir -p $(BUNDLE)/MacOS
	CLANG="$(BLOOD_CC)" ZIG_LIB="$(dir $(realpath $(shell command -v zig)))lib" BLOOD_CC="$(CURDIR)/window/mac/link.sh" \
		$(BLOOD) build app.main --opt 2 --target macos-arm64 -o "$@"

$(BUNDLE)/Info.plist: Info.plist
	mkdir -p $(BUNDLE)
	cp Info.plist "$@"

$(BUNDLE)/Resources/HousePlanner.icns: build/icons
	mkdir -p $(BUNDLE)/Resources
	build/icons mac "$@"

$(BUNDLE)/Resources/assets/textures.pack: assets/textures.pack
	mkdir -p $(BUNDLE)/Resources/assets
	cp assets/textures.pack "$@"

$(BUNDLE)/Resources/assets/models.pack: assets/models.pack
	mkdir -p $(BUNDLE)/Resources/assets
	cp assets/models.pack "$@"

run-mac: mac
	rsync -rltpc "build/House Planner Sim.app" mac:Documents/house-planner/
	ssh mac 'set -e; app="$$HOME/Documents/house-planner/House Planner Sim.app"; \
		plutil -lint "$$app/Contents/Info.plist"; touch "$$app"; \
		/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister -f "$$app"; \
		for pid in $$(pgrep -x HousePlanner); do \
			if ps -p "$$pid" -o command= | grep -Fq "$$app/Contents/MacOS/HousePlanner"; then kill -TERM "$$pid"; while kill -0 "$$pid" 2>/dev/null; do sleep 0.1; done; fi; \
		done; open "$$app"'

web: build/web/index.html

.PHONY: site
site: web
	mkdir -p build/public
	rm -f build/public/program.*.wasm build/public/app.*.js build/public/icon.*.png build/public/*.pack
	build/web/webpage site web build/web/program.wasm build/in.kubre.houseplanner.png build/public

build/web/index.html: $(SOURCES) build/in.kubre.houseplanner.png
	$(call build_page,build/web,house/edition.blood)

demo: build/demo/index.html

build/demo/index.html: $(SOURCES) build/in.kubre.houseplanner.png
	$(call build_page,build/demo,house/edition.demo)

android: build/android/HousePlannerSim.apk

build/android/HousePlannerSim.apk: $(SOURCES) assets/textures.pack assets/models.pack
	PATH="$(dir $(BLOOD)):$$PATH" ANDROID_NDK_HOME="$(NDK)" sh phone/package.sh build/android

.PHONY: windows
windows: build/windows/HousePlannerSim.exe

build/windows/HousePlannerSim.exe: $(SOURCES) build/icons
	mkdir -p build/windows build/windows-link
	build/icons windows build/windows-link/HousePlanner.ico
	install -m 755 window/windows/link.sh build/windows-link/link.sh
	CLANG="$(BLOOD_CC)" BLOOD_CC="$(CURDIR)/build/windows-link/link.sh" \
		$(BLOOD) build app.main --opt 2 --target windows-x64 -o "$@"
