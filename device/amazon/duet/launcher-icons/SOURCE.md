# The home screen's three marks

`material-symbols/` holds three unmodified files of the npm package
`@material-symbols/svg-400` 0.37.0
(`https://registry.npmjs.org/@material-symbols/svg-400/-/svg-400-0.37.0.tgz`, sha256
`0498c1f9a0ab1e4cefb7ff36a56cb5ca5df1b04bace2e11846f2287026a4a4a6`, fetched 2026-10-23),
copied byte for byte out of its `rounded/` directory:

| file | the entry it draws | sha256 |
|---|---|---|
| `grid_view-fill.svg` | All apps | `20faffb885e748af48177fb37b2a61c7d4268b41929e0647ee47ef040d8ada6c` |
| `folder-fill.svg` | Files | `f97b31e3df56d76fc24f4e47862fa6ba31f3e50f4054c3cd418ae99c25071401` |
| `settings-fill.svg` | Settings | `760f7c9f04cab2aca4f96f10691024fe75c085520ca34ad46f85b9a0236b6dde` |

Nothing else of the package is used, and nothing is fetched at build time:
`make_icons.py` reads these three files and writes the Android resources, and
`tools/run-tests.py` (`launcher-icons`) reads the resources back and fails if any
of them is not what the script makes of the file beside it.

`material-symbols/LICENSE` is the package's own Apache-2.0 text, carried here
because the licence asks that it travel with copies.

## Why an existing set rather than four drawings of our own

The four entries have to read as one set, and four marks drawn to match are
only as alike as the hand that drew them. These were drawn together: one
960-unit viewport, one weight, one optical size, filled.

The first attempt here was a geometry script that drew all four from one set of
numbers -- same stroke, same corner radius, one solid element each. It was
consistent and it was ugly ("你自己画的太丑了", the reader, 2026-10-23), which is
the predictable outcome: consistency is the part a script can get right, and
proportion is the part it cannot.

## Why filled marks on a tile

The set before this one was Lucide's outlines, drawn as they are authored: a
24-unit viewport, two units of stroke, nothing around them. The reader looked
at them on the device and said they are not of this time ("ICON 我认为不符合
现代风格", 2026-10-23), and the reason holds up when the panel is taken into
account:

* every application icon on this screen is already a filled square -- WeChat
  Reading's is -- so four line drawings beside them read as sketches rather
  than as applications;
* the panel has no colour, so a mark is recognised by its mass, and a 9 px
  stroke carries very little of it at 112 px;
* this panel renders flat black and flat white better than anything in
  between. A tile is therefore the darkest ink it has, and the mark is the
  paper, with nothing in the middle. (The same reasoning says no to a grey
  tile, which was the alternative looked at: a 112 px field of flat mid grey
  is where any unevenness in the drive shows first -- the bring-up card used
  to draw two such fields deliberately, for exactly that reason.)

The numbers: the viewport is 112 px, the size this screen draws an icon
(`launcher:iconSize` 60dp at `ro.sf.lcd_density` 300); the tile is 90 px of it
with a 20 px corner (22%, the corner current icon shapes use), and the mark is
51 px (57% of the tile), which leaves the margin an icon needs to stay a shape
rather than a filled square.

The tile does not fill the viewport, and 90 is not taste. Launcher3 shrinks an
application's icon until its convex hull is at most 0.6528 of the canvas
(`IconNormalizer`), and only an application's -- the all-applications mark is
the launcher's own drawable and is not shrunk. Drawing the tile at the size
that rule already accepts is what makes the rule do nothing, and every
mark then reaches the screen at the size it was drawn.
`tools/tests/test_icon_normalizer.py` holds the arithmetic against
IconNormalizer's own constants.

## Why these icons

`grid_view` is the mark the reader gave by example at the start: four rounded
squares with nothing around them. `folder` and `settings` are that
family's own words for the other two. They were chosen at 112 px, the size
this screen draws them, against Phosphor's filled family and against the same
four as plain filled marks with no tile.

## What the conversion does

A VectorDrawable draws only `<path>`, and a `<group>` can scale and move one.
So each icon ships as two paths: the tile, written by the script, and the
symbol's own path data, **passed through untouched** inside a group that scales
it by 51/960 and puts it in the middle of the tile. Untouched is the point --
what reaches the screen is provably Google's drawing rather than this script's
arithmetic on it. (Material Symbols draws in a box whose y runs from -960 to 0,
which is why the group's vertical offset is the margin plus the glyph.)

Anything but a single `<path>` in a source file stops the script instead of
being dropped: a silently missing shape is a wrong icon.

The preview the script writes (`--preview`) is built from the converted path
data rather than from the SVG, so a conversion that went wrong is visible there
instead of on the device.

## Where each one is installed

| mark | installed as | route |
|---|---|---|
| All apps | `res/drawable/ic_all_apps_duet.xml` of Launcher3 | `patches/aosp-launcher3/0014` |
| Files | DocumentsUI's `mipmap/ic_app_icon` | product overlay |
| Settings | Settings' `drawable/ic_launcher_settings` | product overlay |
