# Suble's application icon

Every package takes Suble's icon from this folder: the Windows executable and installer, the Linux
desktop entry and the macOS app.

These files are made from `packages/suble/art/icon.svg` by `packages/suble/art/render.py`; to change
the icon, change that master and run the script (it needs rsvg-convert and Pillow) rather than
editing the files here. The same script makes the installer's pictures (`packages/suble/win/wizard*.bmp`)
and the About box's (`src/suble_qt/res/about*.png`).

- `suble.ico` (16, 24, 32, 48, 64 and 256 px) - Windows: the executable, its windows and the installer.
- `16x16.png` ... `256x256.png`, `scalable.svg` - Linux: the desktop entry's icon, installed into the
  hicolor theme under Suble's application ID.
- `suble.icns` (16@2x up to 1024 px) - macOS: the app, its project files and the disk image.
