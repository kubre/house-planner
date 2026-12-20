SOURCES = main.cpp plan.cpp access.cpp arrangement.cpp house_layout.cpp model.cpp interior.cpp exterior.cpp walk.cpp rooms.cpp storage.cpp export.cpp drawing.cpp furniture.cpp controls.cpp floor_plan.cpp land.cpp site.cpp interface.cpp review.cpp
SOURCES += fittings.cpp room_design.cpp floors.cpp furnishings.cpp catalogue_models.cpp furniture_edit.cpp person.cpp walk_path.cpp stairs.cpp lighting.cpp measure.cpp openings.cpp vehicle.cpp ambient.cpp
SOURCES += sunlight.cpp plants.cpp
HEADERS = plan.h drawing.h planner.h model.h fittings.h records.h rendering.h build/example_plans.inc
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -fno-rtti -fno-exceptions -O2
SDK = build/mac
INCLUDES = -I$(SDK)/include -I$(SDK)/include/cairo
BUNDLE = build/House\ Planner.app/Contents
export ZIG_GLOBAL_CACHE_DIR = $(CURDIR)/build/zig-cache

.PHONY: all preview mac-sdk run-mac desktop
all: build/house-planner

build/example_plans.inc: examples/plot_35.house examples/plot_35_home.house examples/roof_terrace.house
	mkdir -p build
	set -e; for plan in $^; do printf 'R"plan('; cat "$$plan"; printf ')plan",\n'; done > "$@.tmp"
	mv "$@.tmp" "$@"

build/house-planner: $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SOURCES) -l:libSDL3.so.0 -l:libcairo.so.2 -o $@

mac-sdk:
	mkdir -p $(SDK)/include $(SDK)/lib
	rsync -aL mac:/opt/homebrew/opt/sdl3/include/SDL3 mac:/opt/homebrew/opt/cairo/include/cairo $(SDK)/include/
	rsync -aL mac:/opt/homebrew/opt/sdl3/lib/libSDL3.dylib mac:/opt/homebrew/opt/cairo/lib/libcairo.dylib $(SDK)/lib/

preview: $(BUNDLE)/MacOS/HousePlanner $(BUNDLE)/Info.plist $(BUNDLE)/Resources/HousePlanner.icns

run-mac: preview
	rsync -rltpc "build/House Planner.app" mac:Documents/house-planner/
	ssh mac 'set -e; app="$$HOME/Documents/house-planner/House Planner.app"; \
		plutil -lint "$$app/Contents/Info.plist"; touch "$$app"; \
		/System/Library/Frameworks/CoreServices.framework/Frameworks/LaunchServices.framework/Support/lsregister -f "$$app"; \
		for pid in $$(pgrep -x HousePlanner); do \
			if ps -p "$$pid" -o command= | grep -Fq "$$app/Contents/MacOS/HousePlanner"; then kill -USR1 "$$pid"; fi; \
		done; open "$$app"'

desktop: all build/in.kubre.houseplanner.png
	printf '%s\n' '[Desktop Entry]' 'Type=Application' 'Name=House Planner' \
		'Exec="$(CURDIR)/build/house-planner"' 'Icon=$(CURDIR)/build/in.kubre.houseplanner.png' \
		'StartupWMClass=in.kubre.houseplanner' 'Categories=Graphics;3DGraphics;Engineering;' > build/in.kubre.houseplanner.desktop

build/in.kubre.houseplanner.png: build/application-icon
	$< "$@"

$(BUNDLE)/MacOS/HousePlanner: $(SOURCES) $(HEADERS)
	mkdir -p $(BUNDLE)/MacOS $(BUNDLE)/Resources
	zig c++ -target aarch64-macos.13.0 -nostdlib++ $(CXXFLAGS) $(INCLUDES) $(SOURCES) -L$(SDK)/lib -lcairo -lSDL3 -o "$@"

$(BUNDLE)/Info.plist: Info.plist
	mkdir -p $(BUNDLE)
	cp Info.plist "$@"

build/application-icon: application_icon.cpp drawing.cpp drawing.h plan.h
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) application_icon.cpp drawing.cpp -l:libcairo.so.2 -o build/application-icon

$(BUNDLE)/Resources/HousePlanner.icns: build/application-icon
	mkdir -p $(BUNDLE)/Resources
	build/application-icon "$@"

ANDROID_NDK_HOME ?= $(HOME)/.local/opt/android-sdk/ndk/29.0.14206865
ANDROID_LIBRARIES = build/android/arm64-v8a/install/lib/libcairo.a build/android/x86_64/install/lib/libcairo.a

.PHONY: android
android: build/android/HousePlanner.apk

$(ANDROID_LIBRARIES) &: android/build_dependencies.sh
	ANDROID_NDK_HOME="$(ANDROID_NDK_HOME)" bash android/build_dependencies.sh arm64-v8a
	ANDROID_NDK_HOME="$(ANDROID_NDK_HOME)" bash android/build_dependencies.sh x86_64

build/android/HousePlanner.apk: $(ANDROID_LIBRARIES) $(filter-out main.cpp,$(SOURCES)) $(HEADERS) $(wildcard android/* android/res/*/*.xml) build/application-icon Makefile
	MAKEFLAGS= "$(ANDROID_NDK_HOME)/ndk-build" -j8 NDK_PROJECT_PATH=null NDK_APPLICATION_MK="$(CURDIR)/android/Application.mk" APP_BUILD_SCRIPT="$(CURDIR)/android/Android.mk" HOUSE_SOURCES="$(SOURCES)" NDK_OUT="$(CURDIR)/build/android/obj" NDK_LIBS_OUT="$(CURDIR)/build/android/lib"
	bash android/package.sh
