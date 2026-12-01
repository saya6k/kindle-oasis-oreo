LOCAL_PATH := $(call my-dir)
ifneq ($(wildcard $(LOCAL_PATH)/SystemWebView.apk),)
include $(CLEAR_VARS)
# The Oasis 1 (duet) image's WebView: RIDI PAPER PRO's Chromium 138 build (see
# PW3-SOURCE.md) in place of apps/SystemWebView's AOSP 128 prebuilt, which the PW3
# image keeps. Same rules as that module: signed with the platform's development
# key, native library kept inside the APK (stored, page-aligned).
LOCAL_MODULE := SystemWebViewM138
LOCAL_MODULE_TAGS := optional
LOCAL_MODULE_CLASS := APPS
LOCAL_MODULE_SUFFIX := $(COMMON_ANDROID_PACKAGE_SUFFIX)
LOCAL_MODULE_TARGET_ARCH := arm
LOCAL_SRC_FILES := SystemWebView.apk
LOCAL_CERTIFICATE := $(DEFAULT_SYSTEM_DEV_CERTIFICATE)
LOCAL_OVERRIDES_PACKAGES := webview SystemWebView
LOCAL_REQUIRED_MODULES := \
        libwebviewchromium_loader \
        libwebviewchromium_plat_support
LOCAL_PREBUILT_JNI_LIBS_arm := @lib/armeabi-v7a/libwebviewchromium.so
include $(BUILD_PREBUILT)
endif
