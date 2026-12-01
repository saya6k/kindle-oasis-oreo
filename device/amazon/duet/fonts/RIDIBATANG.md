# RIDIBatang

RIDI Corporation's serif typeface for e-book reading, `RIDIBatang.otf` as RIDI distributes it
(ridicorp.com/ridibatang, sha256 f13a49c0815d254ac15e392953a0b056613dec08ceb378e54eeed14c4fda9a54).
SIL Open Font License 1.1, copyright RIDI Corporation.

**Not in this repository.** To use it, download it from RIDI and put it here as
`device/amazon/duet/fonts/RIDIBatang.otf` (check the sha256 above). Without it the build
leaves the font and `fonts-ridibatang.xml` out, and Korean is drawn with Noto Sans CJK.

With the font there the image installs it and reads `fonts-ridibatang.xml` (BoardConfig.mk): `fonts.xml`
with one family added, a `ko` family before the CJK collection, so Hangul is drawn with RIDIBatang
in any system language (Latin text stays in Roboto). `tools/tests/test_font_config.py` checks
`fonts.xml` alone; `fonts-ridibatang.xml` is that file plus this one family. One weight (400): bold Korean is
synthesised.
