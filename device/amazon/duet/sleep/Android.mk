LOCAL_PATH := $(call my-dir)
# The sleep pictures (README.md). Modules rather than copied files, so that
# they are listed with their licence (the device's NOTICE) in the image. In
# /system/usr/share rather than /system/media, which the media scanner walks
# at every start.
include $(CLEAR_VARS)
LOCAL_MODULE := duet-sleep-picture-zh
LOCAL_MODULE_CLASS := ETC
LOCAL_MODULE_STEM := sleep-zh.pgm
LOCAL_SRC_FILES := sleep-zh.pgm
LOCAL_MODULE_PATH := $(TARGET_OUT)/usr/share/duet
include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := duet-sleep-picture-en
LOCAL_MODULE_CLASS := ETC
LOCAL_MODULE_STEM := sleep-en.pgm
LOCAL_SRC_FILES := sleep-en.pgm
LOCAL_MODULE_PATH := $(TARGET_OUT)/usr/share/duet
include $(BUILD_PREBUILT)

# The pieces of the line written on the picture (epdc/SleepText.h).
include $(CLEAR_VARS)
LOCAL_MODULE := duet-sleep-glyphs
LOCAL_MODULE_CLASS := ETC
LOCAL_MODULE_STEM := sleep-glyphs.pgm
LOCAL_SRC_FILES := sleep-glyphs.pgm
LOCAL_MODULE_PATH := $(TARGET_OUT)/usr/share/duet
LOCAL_REQUIRED_MODULES := duet-sleep-glyphs-index
include $(BUILD_PREBUILT)

include $(CLEAR_VARS)
LOCAL_MODULE := duet-sleep-glyphs-index
LOCAL_MODULE_CLASS := ETC
LOCAL_MODULE_STEM := sleep-glyphs.txt
LOCAL_SRC_FILES := sleep-glyphs.txt
LOCAL_MODULE_PATH := $(TARGET_OUT)/usr/share/duet
include $(BUILD_PREBUILT)
