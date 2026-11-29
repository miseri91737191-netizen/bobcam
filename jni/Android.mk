LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE    := CamBob
LOCAL_SRC_FILES := CamBob.cpp
LOCAL_CFLAGS    := -O2 -std=c++17 -fno-exceptions -fno-rtti
LOCAL_LDLIBS    := -llog
LOCAL_C_INCLUDES := $(LOCAL_PATH)/aml_headers
include $(BUILD_SHARED_LIBRARY)
