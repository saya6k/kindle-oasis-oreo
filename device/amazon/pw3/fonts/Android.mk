LOCAL_PATH := $(call my-dir)
# RIDIBatang.otf is not in this repository (RIDI's font): put it here to use it.
ifneq ($(wildcard $(LOCAL_PATH)/RIDIBatang.otf),)
include $(CLEAR_VARS)
# Installed only by the Oasis 1 (duet) product, with fonts-duet.xml.
LOCAL_MODULE := RIDIBatang.otf
LOCAL_MODULE_CLASS := ETC
LOCAL_MODULE_TAGS := optional
LOCAL_MODULE_PATH := $(TARGET_OUT)/fonts
LOCAL_SRC_FILES := RIDIBatang.otf
include $(BUILD_PREBUILT)
endif
