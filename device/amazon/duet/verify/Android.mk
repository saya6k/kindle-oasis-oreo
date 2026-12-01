LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE := duet-system-verify
LOCAL_SRC_FILES := SystemVerify.cpp
LOCAL_SHARED_LIBRARIES := libbase libcrypto liblog
LOCAL_CFLAGS := -Wall -Wextra -Werror
LOCAL_CPPFLAGS := -std=c++14
LOCAL_INIT_RC := duet-system-verify.rc
include $(BUILD_EXECUTABLE)
