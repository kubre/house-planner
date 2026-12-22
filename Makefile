SOURCES = main.cpp plan.cpp access.cpp arrangement.cpp house_layout.cpp model.cpp interior.cpp exterior.cpp walk.cpp rooms.cpp storage.cpp export.cpp drawing.cpp furniture.cpp controls.cpp floor_plan.cpp land.cpp site.cpp interface.cpp review.cpp
SOURCES += fittings.cpp room_design.cpp floors.cpp furnishings.cpp catalogue_models.cpp furniture_edit.cpp person.cpp walk_path.cpp stairs.cpp lighting.cpp measure.cpp openings.cpp vehicle.cpp ambient.cpp
SOURCES += sunlight.cpp plants.cpp plan_details.cpp construction.cpp rules.cpp places.cpp room_use.cpp trace.cpp trace_tree.cpp trace_rays.cpp trace_live.cpp trace_gpu.cpp motion.cpp plan_picture.cpp progress.cpp conflicts.cpp sound.cpp roof.cpp wall_pull.cpp repairs.cpp floor_layouts.cpp opening_pull.cpp drafting.cpp working_drawings.cpp drawing_sheets.cpp column_drawing.cpp quantities.cpp drawing_view.cpp cover.cpp
DESKTOP = desktop_input.cpp desktop_input.h
HEADERS = plan.h drawing.h planner.h model.h fittings.h records.h light_types.h surfaces.h shading.h rendering.h trace.h trace_rays.h trace_gpu.h rulebooks.inc build/example_plans.inc
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -fno-rtti -fno-exceptions -fno-math-errno -O2
SDK = build/mac
INCLUDES = -I$(SDK)/include -I$(SDK)/include/cairo
BUNDLE = build/House\ Planner.app/Contents
export ZIG_GLOBAL_CACHE_DIR = $(CURDIR)/build/zig-cache

.PHONY: all preview mac-sdk run-mac desktop
all: build/house-planner

build/example_plans.inc: examples/plot_35.house examples/plot_35_home.house examples/roof_terrace.house examples/chota_house.house examples/lime_court.house examples/sky_studio.house
	mkdir -p build
	set -e; for plan in $^; do printf 'R"plan('; cat "$$plan"; printf ')plan",\n'; done > "$@.tmp"
	mv "$@.tmp" "$@"

build/house-planner: $(SOURCES) $(HEADERS) $(DESKTOP)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SOURCES) desktop_input.cpp -l:libSDL3.so.0 -l:libcairo.so.2 -o $@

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

GRAPHICS = gpu_prelude.metal light_types.h surfaces.h shading.h trace_kernels.metal

build/trace_kernels.inc: $(GRAPHICS)
	mkdir -p build
	set -e; for part in $^; do printf 'R"metal('; grep -vE '^#(pragma once|include ")' "$$part"; printf ')metal",\n'; done > "$@.tmp"
	mv "$@.tmp" "$@"

$(BUNDLE)/MacOS/HousePlanner: $(SOURCES) $(HEADERS) $(DESKTOP) build/trace_kernels.inc
	mkdir -p $(BUNDLE)/MacOS $(BUNDLE)/Resources
	zig c++ -target aarch64-macos.13.0 -nostdlib++ $(CXXFLAGS) $(INCLUDES) $(SOURCES) desktop_input.cpp -L$(SDK)/lib -lcairo -lSDL3 -o "$@"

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

$(ANDROID_LIBRARIES) &: android/build_dependencies.sh graphics_sources.sh
	ANDROID_NDK_HOME="$(ANDROID_NDK_HOME)" bash android/build_dependencies.sh arm64-v8a
	ANDROID_NDK_HOME="$(ANDROID_NDK_HOME)" bash android/build_dependencies.sh x86_64
	touch $(ANDROID_LIBRARIES)

build/android/HousePlanner.apk: $(ANDROID_LIBRARIES) $(filter-out main.cpp,$(SOURCES)) $(HEADERS) $(wildcard android/* android/res/*/*.xml) build/application-icon Makefile
	MAKEFLAGS= "$(ANDROID_NDK_HOME)/ndk-build" -j8 NDK_PROJECT_PATH=null NDK_APPLICATION_MK="$(CURDIR)/android/Application.mk" APP_BUILD_SCRIPT="$(CURDIR)/android/Android.mk" HOUSE_SOURCES="$(SOURCES)" NDK_OUT="$(CURDIR)/build/android/obj" NDK_LIBS_OUT="$(CURDIR)/build/android/lib"
	bash android/package.sh

WEB_PREFIX = build/web-tools/graphics/install
WEB_SOURCES = $(filter-out main.cpp,$(SOURCES)) desktop_input.cpp android/touch.cpp web/application.cpp
WEB_OBJECTS = $(addprefix build/web-tools/objects/,$(WEB_SOURCES:.cpp=.o))
WEB_FONTS ?= /usr/share/fonts/liberation-sans-fonts
WEB_FONT_LICENSE ?= /usr/share/licenses/liberation-sans-fonts/LICENSE

.PHONY: web
web: build/web/index.html

$(WEB_PREFIX)/lib/libcairo.a: web/build_dependencies.sh graphics_sources.sh
	bash web/build_dependencies.sh

build/web-tools/objects/%.o: %.cpp $(HEADERS) desktop_input.h android/touch.h $(WEB_PREFIX)/lib/libcairo.a
	@mkdir -p $(dir $@)
	em++ $(filter-out -O2,$(CXXFLAGS)) -O3 -I. -I$(WEB_PREFIX)/include/cairo -I$(WEB_PREFIX)/include/freetype2 -c $< -o $@

build/web/index.html: $(WEB_OBJECTS) web/index.html web/browser.js build/in.kubre.houseplanner.png Makefile
	mkdir -p build/web
	em++ -O3 $(WEB_OBJECTS) -L$(WEB_PREFIX)/lib -lcairo -lpixman-1 -lfreetype -lpng16 -lz \
		-sEXPORTED_RUNTIME_METHODS=ccall -sALLOW_MEMORY_GROWTH -sINITIAL_MEMORY=64MB -sSTACK_SIZE=4MB -sENVIRONMENT=web -sEXIT_RUNTIME=0 \
		-sSINGLE_FILE -sSINGLE_FILE_BINARY_ENCODE=0 --shell-file web/index.html --pre-js web/browser.js \
		--embed-file $(WEB_FONTS)/LiberationSans-Regular.ttf@regular.ttf --embed-file $(WEB_FONTS)/LiberationSans-Bold.ttf@bold.ttf \
		--embed-file $(WEB_FONT_LICENSE)@font-license.txt --embed-file build/in.kubre.houseplanner.png@icon.png -o $@
