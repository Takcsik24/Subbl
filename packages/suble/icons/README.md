# Suble's application icon

Every package takes Suble's icon from this folder, so replacing the files here replaces it
everywhere: the Windows executable and installer, the Linux desktop entry and the macOS app.

Until Suble has an icon of its own, these are Aegisub's, copied from `src/bitmaps/windows`,
`packages/desktop` and `packages/osx_bundle`. The installer's wizard pictures are Aegisub's too, from
`packages/win_installer`, until Suble has its own.

- `suble.ico` - Windows: the executable, its windows and the installer.
- `16x16.png` ... `64x64.png`, `scalable.svg` - Linux: the desktop entry's icon, installed into the
  hicolor theme under Suble's application ID.
- `suble.icns` - macOS: the app, its project files and the disk image.
