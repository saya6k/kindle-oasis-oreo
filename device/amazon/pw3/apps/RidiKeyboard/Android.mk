LOCAL_PATH := $(call my-dir)
include $(CLEAR_VARS)
LOCAL_MODULE_TAGS := optional
LOCAL_PACKAGE_NAME := RidiKeyboard
LOCAL_OVERRIDES_PACKAGES := LatinIME PinyinIME
LOCAL_SRC_FILES := $(call all-java-files-under, src)
LOCAL_RESOURCE_DIR := $(LOCAL_PATH)/res
LOCAL_CERTIFICATE := shared
LOCAL_USE_AAPT2 := true
LOCAL_SDK_VERSION := current
include $(BUILD_PACKAGE)
