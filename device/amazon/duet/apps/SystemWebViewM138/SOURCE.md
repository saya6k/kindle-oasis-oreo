# System WebView (Chromium 138, RIDI PAPER PRO build) — Oasis 1 only

`SystemWebView.apk` is Chromium 138.0.7204.183's `system_webview_apk` (package `com.android.webview`,
versionCode 720418300, minSdk 26, 32-bit ARM only), built for this port on 2026-11-30 exactly as RIDI
PAPER PRO builds its WebView (INO-33/ridi-paper-pro-webview, `m138/`, CP2-E):

- source: the official tarball `chromium-138.0.7204.183.tar.xz` (sha256
  `88470f24ce2609eee1cff5c769f945345e04dc6e3dccc638caee57fa53e33bf2`) with RIDI's eight patches
  `m138/patches/0001..0008` (CPU-only, GLES2-free policy; drawing straight into software canvases;
  a frame cap of eight a second and damage-only redraw; no on-device model service or Dawn; Widevine
  off; damage-limited invalidation and built-in ad blocking; no WebView DevTools icon), which reproduce
  RIDI's `result_tree` `bb85aeef7f54ea9fb9dc80c12205612a95ef9a30`;
- build settings: RIDI's `m138/args.gn` unchanged (`is_official_build=false`, speed over size,
  Cortex-A9 tuning, PGO, no ThinLTO), `ninja -C out/m138_arm_opt system_webview_apk`.

Result: 114,205,747 bytes, sha256 `46a2c3d59fa6c5e6f9eecd321108d1da413346038dd65f1d59c388453e9dab77`; `lib/armeabi-v7a/libwebviewchromium.so`
100,927,140 bytes, stored. AOSP's official 128 (apps/SystemWebView) is 86,760,206 bytes, its library
73,636,780: an official build optimises for size and links with ThinLTO, which RIDI's settings turn off.

Measured on the device on koa1-dev35 (this APK bind-mounted over the 128 one, framework restarted,
`version=138.0.7204.183` in the log; the Browser2 shell started afresh per page, 45 s, one run each):

| page | CPU s 128 / 138 | PSS MB 128 / 138 |
|---|---|---|
| github.com | 33.6 / 30.5 | 130 / 144 |
| m.naver.com | 39.7 / 40.7 | 137 / 156 |
| ridibooks.com | 41.4 / 41.3 | 160 / 175 |

The same CPU (with 138's Java part running without its precompiled code in that test), 14-19 MB more
memory, the same rendering; RIDI's E Ink patches on top. Chosen by the owner on 2026-11-30.

Not kept in the source tree (`*.apk` is ignored) and not downloadable from anywhere:
`tools/fetch-prebuilts.py --check` checks it against `apps/prebuilts.json`, and a missing copy has to
be built as above.
