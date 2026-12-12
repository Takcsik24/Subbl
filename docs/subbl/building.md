# Building Subbl for Windows on your own machine

The CI job builds every dependency from scratch on a fresh runner, which is why it takes the best part
of an hour. On your own machine that happens once; after it, a build takes a minute or two, so this is
the quick way to see a change.

## Once

0. **Git for Windows**, which besides git brings the `sed` and `grep` that LuaJIT's build runs. The
   script finds them in Git's own `usr\bin` folder, so there is nothing to set up by hand.
1. **Visual Studio 2022**, Community is fine, with the **Desktop development with C++** workload
   (that gives the MSVC compiler and the Windows SDK).
2. **Qt 6.8 for MSVC 2022 64-bit**. Either the Qt Online Installer (tick *Qt 6.8 > MSVC 2022 64-bit*),
   or from a terminal:

   ```
   pip install aqtinstall
   aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O C:\Qt
   ```
3. **Python 3**, then `pip install meson ninja`.

## Every time

From the repository folder, in PowerShell:

```
powershell -ExecutionPolicy Bypass -File tools\build-windows.ps1
```

It finds Visual Studio and Qt, configures the build the way the CI job does, compiles, and leaves the
portable copy in `subbl-win\` - the same layout as the downloadable zip, `config.ini` and all. Switches:

| Switch | What it does |
| --- | --- |
| `-Tests` | also builds and runs the Qt tests |
| `-Run` | starts the program when it is built |
| `-Clean` | throws `build\` away and configures from scratch |
| `-QtDir <path>` | the Qt folder to use, when it is not under `C:\Qt` |

The first run prints a lot while it builds zlib, freetype, harfbuzz, fribidi and libass; that is the
quarter of an hour you only pay once.

If it stops saying meson or ninja is not found, they are not installed, or pip put them in a folder
Windows does not look in. `pip install meson ninja` installs them; the script then looks for them where
pip puts them, so a plain `pip install` is enough even when `meson` by itself does nothing in a terminal.
After a configure that failed, add `-Clean` to the next run so it starts a fresh build folder.

The build folder and `subbl-win\` are ignored by git, so nothing from a local build lands in a commit.
