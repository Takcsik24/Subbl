#!/usr/bin/env python3
# Copyright (c) 2026, the Suble authors
#
# Permission to use, copy, modify, and distribute this software for any purpose with or without
# fee is hereby granted, provided that the above copyright notice and this permission notice
# appear in all copies.
#
# THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS
# SOFTWARE INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE
# AUTHOR BE LIABLE FOR ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES
# WHATSOEVER RESULTING FROM LOSS OF USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT,
# NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR PERFORMANCE
# OF THIS SOFTWARE.

"""Make every picture Suble ships from the three masters in this folder.

    icon.svg      -> packages/suble/icons: suble.ico, suble.icns, the Linux PNGs and scalable.svg
    installer.svg -> packages/suble/win: the installer's side panel, at Aegisub's two sizes
    icon.svg      -> packages/suble/win: the installer's corner logo, at Aegisub's two sizes
    about.svg     -> src/suble_qt/res: the picture at the top of the About box, at 1x and 2x

Needs rsvg-convert (librsvg) and Pillow. Run it from anywhere after changing a master:
    python3 packages/suble/art/render.py
"""

import io
import shutil
import subprocess
from pathlib import Path

from PIL import Image

ART = Path(__file__).resolve().parent
ROOT = ART.parents[2]
ICONS = ROOT / 'packages/suble/icons'
WIN = ROOT / 'packages/suble/win'
RES = ROOT / 'src/suble_qt/res'

WHITE = (255, 255, 255)


def render(svg, width, height):
    """The SVG drawn at exactly width x height, with its transparency."""
    png = subprocess.run(['rsvg-convert', '-w', str(width), '-h', str(height), str(svg)],
                         check=True, capture_output=True).stdout
    return Image.open(io.BytesIO(png)).convert('RGBA')


def on_white(picture, width, height):
    """The picture fitted inside width x height, centred on white: Inno Setup's bitmaps have no
    transparency, and the installer's pages are white behind them."""
    scale = min(width / picture.width, height / picture.height)
    fitted = picture.resize((max(1, round(picture.width * scale)), max(1, round(picture.height * scale))),
                            Image.LANCZOS)
    canvas = Image.new('RGB', (width, height), WHITE)
    canvas.paste(fitted, ((width - fitted.width) // 2, (height - fitted.height) // 2), fitted)
    return canvas


def icons():
    svg = ART / 'icon.svg'
    # Windows: the sizes Aegisub's own .ico holds, each drawn at its size rather than shrunk from one.
    ico = [render(svg, s, s) for s in (256, 64, 48, 32, 24, 16)]
    ico[0].save(ICONS / 'suble.ico', format='ICO', sizes=[i.size for i in ico], append_images=ico[1:])
    # macOS: 16 up to 1024, the retina sizes included.
    icns = [render(svg, s, s) for s in (1024, 512, 256, 128, 64, 32, 16)]
    icns[0].save(ICONS / 'suble.icns', format='ICNS', append_images=icns[1:])
    # Linux: the hicolor sizes the desktop entry installs, and the master itself as the scalable one.
    for s in (16, 22, 24, 32, 48, 64, 128, 256):
        render(svg, s, s).save(ICONS / f'{s}x{s}.png')
    shutil.copyfile(svg, ICONS / 'scalable.svg')


def installer():
    side = render(ART / 'installer.svg', 438, 840)
    on_white(side, 164, 314).save(WIN / 'wizard.bmp')
    on_white(side, 219, 386).save(WIN / 'wizard-large.bmp')
    logo = render(ART / 'icon.svg', 256, 256)
    on_white(logo, 55, 58).save(WIN / 'wizard-small.bmp')
    on_white(logo, 73, 71).save(WIN / 'wizard-small-large.bmp')


def about():
    svg = ART / 'about.svg'
    render(svg, 420, 240).save(RES / 'about.png')
    render(svg, 840, 480).save(RES / 'about@2x.png')


if __name__ == '__main__':
    icons()
    installer()
    about()
    print('Rendered the icon, the installer pictures and the About picture.')
