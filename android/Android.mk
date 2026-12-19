LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := house_planner
LOCAL_SRC_FILES := native.cpp downloads.cpp touch.cpp $(addprefix ../,$(filter-out main.cpp,$(HOUSE_SOURCES)))
prefix := $(LOCAL_PATH)/../build/android/$(TARGET_ARCH_ABI)/install
LOCAL_C_INCLUDES := $(LOCAL_PATH)/.. $(prefix)/include/cairo $(prefix)/include/freetype2
LOCAL_CPPFLAGS := -std=c++17 -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic -O2
LOCAL_LDLIBS := -L$(prefix)/lib -lcairo -lpixman-1 -lfreetype -lpng16 -lz -landroid -llog -lm
LOCAL_LDFLAGS := -Wl,-z,max-page-size=16384
LOCAL_STATIC_LIBRARIES := android_native_app_glue
include $(BUILD_SHARED_LIBRARY)
$(call import-module,android/native_app_glue)
