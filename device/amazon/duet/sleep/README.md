# Sleep picture

When the screen turns off, the display HAL first draws a picture and then powers the panel down
(`opsSleep` in `gralloc/framebuffer.cpp`).

## Why draw anything

An E Ink panel keeps its image without power. Turning the screen off is meant to make the content
disappear, which happens by itself on an LCD; on E Ink, unless something is drawn, the page being
read stays on the screen. A screen that looks normal but does not respond also looks frozen.

## Pictures

On the Oasis 1 the Kindle's own sleep pictures are shown when they have been copied from the device
(`../kindle-assets`); the two below are the fallback.

| File | When | What |
|---|---|---|
| `sleep-zh.pgm` | system language Chinese (`persist.sys.locale`, or `ro.product.locale` when unset, starting with `zh`) | `art.png` with the title "读书无禁区" |
| `sleep-en.pgm` | any other language | `art.png` as it is, titled "Reading knows no forbidden zones" |

- **`art.png`**: made by readom's author on 2026-10-15 with an image model (a unicorn reading on a
  globe). The original is 1086x1448; the middle 1072 columns are used.
  - Licence: generated with OpenAI's GPT image model; OpenAI's terms give the rights in the output
    to the user, so the picture and the two sleep pictures made from it are released under
    Apache-2.0 with the project.
- **How they are made**:
  ```
  make-sleep-picture.py pictures art.png LXGWWenKai-Regular.ttf .
  make-sleep-picture.py glyphs LXGWWenKai-Regular.ttf sleep-glyphs.pgm sleep-glyphs.txt
  ```
  - The Chinese title is set in LXGW WenKai v1.522 (SIL OFL 1.1), used only to make the images and
    not shipped.
- Installed to `/system/usr/share/duet/` (not `/system/media`, which the media scanner walks on
  every start).

## Refresh

- **Screen off:** a full GC16 update, with one black flash. GL16 would leave a faint ghost of the
  previous page inside the picture.
- **Wake:** the HAL remembers the picture is on screen (`Panel::assumeShown`); the first frame is
  treated as a normal page turn (GL16, no flash) and counts towards the full refresh every 20 pages.

**Format:** 8-bit binary PGM (P5), exactly the size of the screen (`epdc/Picture.h`). The HAL reads
it line by line and dithers it to the panel's 16 levels (`epdc/Dither.h`).
