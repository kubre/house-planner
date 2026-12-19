LOCAL_PATH := $(call my-dir)
prefix := $(LOCAL_PATH)/../build/android/$(TARGET_ARCH_ABI)/install

include $(CLEAR_VARS)
LOCAL_MODULE := cairo
LOCAL_SRC_FILES := $(prefix)/lib/libcairo.a
include $(PREBUILT_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := pixman
LOCAL_SRC_FILES := $(prefix)/lib/libpixman-1.a
include $(PREBUILT_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := freetype
LOCAL_SRC_FILES := $(prefix)/lib/libfreetype.a
include $(PREBUILT_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := png
LOCAL_SRC_FILES := $(prefix)/lib/libpng16.a
include $(PREBUILT_STATIC_LIBRARY)

include $(CLEAR_VARS)
LOCAL_MODULE := house_planner
LOCAL_SRC_FILES := native.cpp downloads.cpp touch.cpp $(addprefix ../,$(filter-out main.cpp,$(HOUSE_SOURCES)))
LOCAL_C_INCLUDES := $(LOCAL_PATH)/.. $(prefix)/include/cairo $(prefix)/include/freetype2
LOCAL_CPPFLAGS := -std=c++17 -fno-exceptions -fno-rtti -Wall -Wextra -Wpedantic -O2
LOCAL_LDLIBS := -lz -landroid -llog -lm
LOCAL_LDFLAGS := -Wl,-z,max-page-size=16384
LOCAL_STATIC_LIBRARIES := cairo pixman freetype png android_native_app_glue
include $(BUILD_SHARED_LIBRARY)
$(call import-module,android/native_app_glue)
