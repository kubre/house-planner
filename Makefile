SOURCES = main.cpp plan.cpp access.cpp arrangement.cpp house_layout.cpp model.cpp interior.cpp exterior.cpp walk.cpp rooms.cpp storage.cpp export.cpp drawing.cpp furniture.cpp controls.cpp floor_plan.cpp land.cpp site.cpp interface.cpp review.cpp
HEADERS = plan.h drawing.h planner.h model.h
CXXFLAGS = -std=c++17 -Wall -Wextra -Wpedantic -fno-rtti -fno-exceptions -O2
SDK = build/mac
INCLUDES = -I$(SDK)/include -I$(SDK)/include/cairo
BUNDLE = build/House\ Planner.app/Contents
export ZIG_GLOBAL_CACHE_DIR = $(CURDIR)/build/zig-cache

.PHONY: all preview mac-sdk
all: build/house-planner

build/house-planner: $(SOURCES) $(HEADERS)
	mkdir -p build
	$(CXX) $(CXXFLAGS) $(INCLUDES) $(SOURCES) -l:libSDL3.so.0 -l:libcairo.so.2 -o $@

mac-sdk:
	mkdir -p $(SDK)/include $(SDK)/lib
	rsync -aL mac:/opt/homebrew/opt/sdl3/include/SDL3 mac:/opt/homebrew/opt/cairo/include/cairo $(SDK)/include/
	rsync -aL mac:/opt/homebrew/opt/sdl3/lib/libSDL3.dylib mac:/opt/homebrew/opt/cairo/lib/libcairo.dylib $(SDK)/lib/

preview: $(BUNDLE)/MacOS/HousePlanner $(BUNDLE)/Info.plist $(BUNDLE)/Resources/HousePlanner.icns

$(BUNDLE)/MacOS/HousePlanner: $(SOURCES) $(HEADERS)
	mkdir -p $(BUNDLE)/MacOS $(BUNDLE)/Resources
	zig c++ -target aarch64-macos.13.0 -nostdlib++ $(CXXFLAGS) $(INCLUDES) $(SOURCES) -L$(SDK)/lib -lcairo -lSDL3 -o "$@"

$(BUNDLE)/Info.plist: Info.plist
	mkdir -p $(BUNDLE)
	cp Info.plist "$@"

$(BUNDLE)/Resources/HousePlanner.icns: application_icon.cpp drawing.cpp drawing.h plan.h
	mkdir -p $(BUNDLE)/Resources
	$(CXX) $(CXXFLAGS) $(INCLUDES) application_icon.cpp drawing.cpp -l:libcairo.so.2 -o build/application-icon
	build/application-icon "$@"
