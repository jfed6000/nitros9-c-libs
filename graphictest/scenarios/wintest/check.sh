#!/usr/bin/env bash
# Read only the finished private disk; never modify the input boot image.
set -eu
: "${GXTEST_RESULTS:?}"
: "${GXTEST_RUN_TOKEN:?}"
# Creation of the unique file proves the shell accepted redirection. Some
# utility versions produce no redirected output, so a zero-length file is valid.
os9 dir "$GXTEST_RESULTS/disk.dsk," > "$GXTEST_RESULTS/exit-directory"
python3 - "$GXTEST_RESULTS/exit-directory" "w$GXTEST_RUN_TOKEN" <<'PY_MARKER'
from pathlib import Path
import sys
assert sys.argv[2] in Path(sys.argv[1]).read_text().split(), 'unique shell marker missing'
PY_MARKER
echo '[wintest] SPACE returned to the shell (unique marker verified)'
python3 - "$GXTEST_RESULTS/actual" <<'PY_CHECK'
from pathlib import Path
import sys
from PIL import Image, ImageChops
root = Path(sys.argv[1])
images = [Image.open(root / (name + '.png')).convert('RGB') for name in (
    '01-window-a', '02-palette-changed', '03-window-b',
    '04-window-a-restored', '05-palette-restored')]
equal = lambda a, b: ImageChops.difference(a, b).getbbox() is None
assert not equal(images[0], images[1]), 'UP did not change the palette'
assert not equal(images[1], images[2]), 'RIGHT did not select distinct window B'
assert equal(images[1], images[3]), 'LEFT did not preserve window A pixels/palette'
assert equal(images[0], images[4]), 'DOWN did not restore the original palette'
for i, image in enumerate(images):
    counts = {rgb: count for count, rgb in image.getcolors(image.width * image.height)}
    expected = ((255, 0, 0), (0, 255, 0)) if i in (0, 4) else ((0, 0, 255), (255, 255, 0))
    assert all(counts.get(rgb, 0) > 500 for rgb in expected), (i, 'missing colored primitives')
print('[wintest] palette colors and pixel-exact window/palette restoration verified')
PY_CHECK
