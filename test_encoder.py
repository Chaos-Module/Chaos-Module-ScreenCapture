# SPDX-License-Identifier: Apache-2.0
from pathlib import Path
import subprocess
import tempfile
from PIL import Image

with tempfile.TemporaryDirectory() as tmp:
    exe = Path(tmp) / 'encode.exe'
    for w, h in [(1, 1), (17, 19), (224, 2), (336, 480), (432, 514)]:
        flags = ['-DCHAOS_DISPLAY_WIDTH=432', '-DCHAOS_DISPLAY_HEIGHT=514'] if w == 432 else []
        subprocess.run(['clang', '-Wall', '-Wextra', '-Werror', '-O2', '-D_CRT_SECURE_NO_WARNINGS',
                        *flags, Path(__file__).with_name('encode_test.c'), '-o', exe], check=True)
        for kind, fmt in enumerate(['BMP', 'PNG', 'PNG', 'GIF']):
            path = Path(tmp) / 'image'
            subprocess.run([exe, str(kind), str(w), str(h), path], check=True, timeout=10)
            with Image.open(path) as im:
                assert im.format == fmt and im.size == (w, h)
                assert getattr(im, 'n_frames', 1) == (2 if kind >= 2 else 1)
                for i in range(2 if kind >= 2 else 1):
                    im.seek(i)
                    if kind >= 2:
                        assert im.info['duration'] == 70
                    expected = bytes(c for y in range(h) for x in range(w)
                                     for c in (255*(x%2), 255*(y%2), 255*i))
                    assert im.convert('RGB').tobytes() == expected
print('20 images decoded and compared pixel by pixel')
