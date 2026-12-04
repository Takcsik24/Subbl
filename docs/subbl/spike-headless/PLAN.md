# Headless core spike (RESULT: lean Lua host builds and runs without wx; see bottom)

Goal: prove that the ASS model, subtitle formats, libass wrapper and the Lua automation host can be built and run without wxWidgets, video, audio or `agi::Context`, so Subbl's core can be a GUI-free library.

## Method
1. Find what the automation host needs from `agi::Context` (see STUBS.md; counted by grep in `auto4_lua.cpp`, `auto4_base.cpp`, `auto4_lua_assfile.cpp`, `ass_file.cpp`).
2. Replace `Context` with a narrow `HostContext` interface; stub video, audio, keyframes, timecodes.
3. Build a `core_headless` library and a small CLI that loads an .ass, runs a Lua macro, and writes the result (build draft: `meson.build.draft`).
4. Compare results with Aegisub's own tests.

## Pass / fail criteria
| # | Check | Pass |
|---|---|---|
| 1 | `core_headless` links with no wx symbols (`nm`/`ldd` shows no wx) | yes |
| 2 | ASS round trip of 5 real files (incl. extradata, unknown headers, `YCbCr Matrix`) is byte-identical or differs only as Aegisub itself does | yes |
| 3 | `automation/tests` Lua tests that do not need video/audio pass | all |
| 4 | Time/video API calls return nil/0 without crashing | yes |
| 5 | libass renders a 800x12000 page with a drawing and `\an5` text, time < agreed limit | measured |
| 6 | A TXT `SubtitleFormat` writes one line per bubble, ordered by serial | yes |

Fail early if step 2 needs more than a thin interface (more than about 30 methods, or deep `Context` ownership changes).

## Known unknowns
- Whether `auto4_lua.cpp` (48 header closure, 14 wx) splits cleanly; `auto4_base.cpp` has a wx-based progress/dialog layer.
- Whether the libaegisub sources listed in `libaegisub/meson.build` all build without audio (`audio/*`) and without the PCH.
- LuaJIT vs Lua 5.2 behaviour.

Tool: `closure.py` (`python3 -I closure.py <repo root> src/<file>.cpp ...`) prints include-closure size and wx headers per entry file.

## Result

The spike passed for the Lua automation part. The ASS model, formats, libass provider and the `subbl-lua` host build and run without wxWidgets, video, audio or `agi::Context`; CI run 47214212073 is green, the Aegisub baseline (376 tests) is unaffected, and the headless binary has no wx dependency. Details, bugs found and open items are at the end of `HOSTCONTEXT.md`.
