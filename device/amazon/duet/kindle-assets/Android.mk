LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := duet-kindle-assets
LOCAL_SRC_FILES := kindle_assets.cpp
LOCAL_SHARED_LIBRARIES := libpng liblog libziparchive
LOCAL_CFLAGS := -Wall -Wextra -Werror
include $(BUILD_EXECUTABLE)
