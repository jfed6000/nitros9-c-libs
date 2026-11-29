# Focused window regression

`graphictest/wintest.c` exercises CGFX through two type-7, 640×200, four-color
windows. It draws a line/box, a filled bar, a circle/fill, and a point/line.
It explicitly selects the standard 8×8 font and flushes buffered output at
state boundaries. Every API error is checked; cleanup disables key sensing
and closes both paths, including on setup failures.

| Capture | Action | Expected state |
| --- | --- | --- |
| 01-window-a | Start | A: red/green shapes, white outlines and text |
| 02-palette-changed | UP | A: blue/yellow; geometry unchanged |
| 03-window-b | RIGHT | B: distinct box/bar geometry and title |
| 04-window-a-restored | LEFT | Identical pixels to capture 02 |
| 05-palette-restored | DOWN | Identical pixels to capture 01 |

SPACE then closes both windows. The scenario types a command without spaces
(`mfree>w<run-token>`); the host postcheck requires that uniquely named,
nonempty marker file on the finished private disk. The probe cannot itself
press SPACE and accidentally terminate a still-running test. No marker is
written to the source boot image.

All five captures use exact pixel comparison (zero delta, zero differing
pixels). `check.sh` additionally checks color populations, palette changes,
window distinction and pixel-exact restoration independently of the goldens.

Run with the standard library recipe disk and CoCo 3 MAME ROMs:

```
make graphics-test-wintest MAME_ROMPATH=/path/to/roms
```

The test requires the recipe's grfdrv and SYS fonts. Results produced on an
uninitialized graphics boot must not be accepted as references. The program
holds each state until keyboard input, so snapshots do not depend on animation
or random seeds. Reference images were inspected before a separate clean run
against them.

## CMOC conditional promotion

Local CMOC 0.1.101 emitted an incorrect signed-byte promotion for an int
argument selected by `alternate ? 80 : 128`. The [small reproducer](conditional-promotion.c)
compiled with `cmoc --os9 -S conditional-promotion.c` emits:

```
LDB #$50
... conditional branch ...
LDB #$80
SEX                 ; yields $FF80 (-128), not $0080 (128)
```

That gave window A a negative bar endpoint and interrupted its drawing.
The test uses explicit branches with int arguments instead. No compiler change
is required, and the bad result is not part of the reference images. This
records the local compiler behavior; it has not been submitted upstream.

## Recorded validation

[Validation metadata](validation.json) identifies the module, library, boot and
reference-image hashes. All eight graphics scenarios pass (19 captures),
along with negative checks for a Lua assertion after a matching capture and a
stale exit marker. The focused recipe disk was used for local graphics tests;
the full console-unit suite and physical hardware were not run locally.

With CMOC 0.1.101 and the same rebuilt libraries, the module is 3,704 bytes versus 7,853 for the former maze
copy. Initial data/stack reservation is 2,366 bytes versus 24,576. The explicit
stack allowance is now 2,048 bytes, down from 5,518.
