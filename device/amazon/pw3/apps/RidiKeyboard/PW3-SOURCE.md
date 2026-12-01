# RidiKeyboard

RIDI PAPER PRO's input method: `java/lite/` of
[INO-33/ridi-paper-pro-android-patches](https://github.com/INO-33/ridi-paper-pro-android-patches)
`patches/packages/inputmethods/LatinIME.patch`, copied unchanged. A Korean 2-set (두벌식) and an English
QWERTY layout on the platform KeyboardView, with no dictionary or prediction. RIDI builds it in place of
LatinIME; here it is its own module, installed only on the Oasis 1 (duet) image instead of PinyinIME, so
it is the only input method there and the system takes it as the default. Apache-2.0 (that repository's
LICENSE).
