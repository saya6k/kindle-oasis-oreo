# kindle-oasis-oreo

한국어: [README.md](README.md)

An Android 8.1 (Oreo) port for the Kindle Oasis 1 (8th generation, 2016, firmware 5.16.2.1.1), built on [hbyxabc/readom](https://github.com/hbyxabc/readom) `1ff87b9` (Android 8.1 for another Kindle model). This repository supports the Oasis 1 only.

> A personal project, unrelated to Amazon or RIDI. Using it is your own responsibility.

## What it shares with readom

- It writes no partition and changes no bootloader. The system is two image files on the Kindle's user area (FAT), started by handing over from the stock kernel. Holding the power button down returns to the stock Kindle.
- Data that differs from device to device (waveform, Wi-Fi firmware and calibration, MAC, serial number) is not in the repository; the installer takes it from your own device.
- readom's design records and measurements were taken on its original device, so they are not kept here. They are in [readom `1ff87b9`'s docs/](https://github.com/hbyxabc/readom/tree/1ff87b9/docs), and a `readom:docs/…` in a code comment or a patch description points at them.

## What works on the Oasis 1

All of it was checked on a device. Each patch's record is in [patches/VERIFICATION.md](patches/VERIFICATION.md).

| Area | What |
|---|---|
| Boot | Handover profile 3 (`boot/profiles/duet-5.16.2.1.1.json`, 2G/2G split, two RAM banks), the duet kernel (`config/models/duet.config`, Falcon off) |
| Display and touch | EPDC 1072×1448 at rotation 0 (UR), cyttsp4 touch |
| Wi-Fi | BCM4343W through the backports-4.4.2 brcmfmac (`patches/backports-4.4.2/`). The stock `dhd.ko` lays out its structures differently and cannot be used |
| Page keys | GPIO5_14/GPIO5_11 as gpio-keys (`patches/android-core/1058`) |
| Rotation | BMA2x2 accelerometer (third I2C bus, 0x18, Bosch's GPL driver, `1061`), a sensor HAL (`device/amazon/duet/sensors/`), placement P7 measured. 0°/180° grip turning (`frameworks/base 0084, 0096`) |
| Battery | The combined level with the cover's battery, and the charging mark when only the cover is attached (`1060`, `health/`) |
| Power off | The MAX77696 used to turn itself back on at once: the RTC, watchdog and manual-reset wakes are cleared before power-off (`1063`–`1065`). After power-off, hold the power key for about 10 seconds to start |
| Screen | A full refresh on app switches, an E Ink app chooser, the front light kept until sleep, the stock Kindle power-off picture (`0092`–`0095`) |
| Korean | Korean and Asia/Seoul by default, a Korean 2-set keyboard (`apps/RidiKeyboard`, RIDI PAPER PRO's Apache-2.0 code) |
| Settings | A settings screen laid out like the Kindle's (`patches/aosp-settings/0010`–`0015`). Its icons and the Amazon Ember font are not in the repository; they are copied from your own Kindle at run time (`kindle-assets`) |
| Browser | A light Browser2 with only an address bar (RIDI PAPER PRO, Apache-2.0) |
| Release build | A `user` build (no su, adb off by default, your own keys). Kyobo eBook, Kyobo Library, Aladin eBook and YES24 (with USB debugging off) checked |
| Compiled apps | dex2oat runs with `dalvik.vm.dex2oat-Xmx=192m` (`duet.mk`); with AOSP's 512m it could not reserve its heap on the 2G/2G kernel and every app ran on the JIT alone (koa1-dev41) |

## What this repository does not have

- **RIDI's binaries**: RIDI's artwork is left out of the patches too (the result is the same). Two things are optional:
  - **RIDI Batang** (OFL-1.1): put it in as [fonts/RIDIBATANG.md](device/amazon/duet/fonts/RIDIBATANG.md) says and Hangul is drawn in RIDI Batang. Without it, Noto Sans CJK.
  - **Chromium 138 WebView**: build it as [apps/SystemWebViewM138/SOURCE.md](device/amazon/duet/apps/SystemWebViewM138/SOURCE.md) says and it is used. Without it, AOSP's 128.
- **Signing keys**: a release build is signed with keys you make yourself with `tools/make-release-keys.sh`.

## Building

In readom's build VM (or an x86-64 Linux container that reproduces its paths and host name):

```bash
bash /mnt/port/tools/build-duet.sh koa1-dev42          # userdebug, for testing
bash /mnt/port/tools/build-duet.sh koa1-dev42 user     # user, for release (keys in /release-keys)
```

The results are `/mnt/build-share/entry-<version>/launcher/Readom.sh` and `payload-<version>/readom-system-<version>.img.zst`. Setting the build environment up from nothing is in [docs/build-environment.en.md](docs/build-environment.en.md); the tests and how to change a patch are in `CONTRIBUTING.en.md`.

## Installing

1. Put `Readom.sh` and `readom-system-*.img.zst` in `documents/` of a jailbroken Oasis 1.
2. Open Readom in the library **with USB unplugged** (plugged in, it shows E104).
3. The first time you move to a build that changes the data image size (1.75 GiB), delete `android/data.img` before installing.

### Error codes

The codes an installation screen stops on.

| Code | Meaning | What to do |
|---|---|---|
| E101 | The model or firmware version does not match | No file was changed. If the firmware is older, update to 5.16.2.1.1 and tap again; if Readom is then gone from the library, jailbreak once more |
| E102 | Battery below 40 % and not charging | Charge it, then tap again |
| E103 | The previous installation is still running | Wait for it to finish |
| E104 | The Kindle is connected to a computer | Eject the Kindle drive, unplug the cable and tap again. A charger is fine |
| E201 | The download stopped | Check Wi-Fi and tap again to continue. You can also copy `readom-system-*.img.zst` into `documents/` yourself |
| E202 | A download is needed but Wi-Fi is not connected | Connect Wi-Fi, or copy `readom-system-*.img.zst` into `documents/`, then tap again |
| E203 | The download cannot be confirmed as safe | Check the Kindle's date and time first. If they are right and it comes back, please report it |
| E302 | The package was incomplete or damaged and has been deleted | Tap again, or copy the file again |
| E303 | A problem with this release itself | Use the previous version, and report it with the `android/logs` folder |
| E304 | The Android data on the Kindle is from an incompatible version | Keep using the earlier version. If you have never installed Android, delete `android/data.img` from a computer and tap again |
| E401 | Not enough space | Delete as many books as the screen says, then tap again |
| E402 | Reading or writing the storage failed | Restart the Kindle and tap again |
| E403 | Out of memory | Restart the Kindle and tap again |
| E404 | The Kindle drive's filesystem is inconsistent (the place to write is shared with another file) | Nothing was written there. Connect the Kindle to a computer, let it check and repair the drive, then tap again |

## Notes

- The first installation of a build signed with a different key resets system settings and **drops the permissions of the apps you installed**. Reinstalling each app over itself from its own APK (`adb install -r`, or `adb install-multiple -r` for split APKs) brings them back with their data and sign-ins; runtime permissions are asked for again. Upgrading between builds signed with the same key does not do this.
- Some Korean e-book apps refuse to run while USB debugging or `su` is present. Use a release build with debugging off.
- The first start after an upgrade compiles the installed apps (up to a couple of minutes each, one CPU busy); a newly installed app takes longer to install for the same reason.
- The adb serial number follows the product and changed when the platform was renamed to duet (koa1-dev40); a computer that had authorised the old one asks again.
- The page keys swap when the screen is turned over (frameworks/native 0010, from koa1-dev42). RIDIPAPER 4 swaps them itself as well; if its keys run backwards after a turn, change its own page-key setting.
- Upgrading to a build whose default home screen changed adds only the default entries that are missing to a home screen that already exists, and leaves what you moved or added where it is. A default icon you removed yourself comes back once, in that build.

## Licence

As readom: Apache-2.0, with GPL-2.0 for the kernel patches and `boot/`. Each file's licence is in [REUSE.toml](REUSE.toml) and [LICENSES/](LICENSES/), and the third-party components in the image are in `THIRD_PARTY.en.md`.

## Credits

- [hbyxabc/readom](https://github.com/hbyxabc/readom): the base of this port
- [INO-33](https://github.com/INO-33)'s RIDI PAPER PRO Android port: the keyboard, the browser, the settings screen, the E Ink tuning and how to build the WebView
