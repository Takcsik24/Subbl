# Lua host split: design proposal (steps 1 to 4 implemented; lean host chosen and built)

Status: proposal for review. Based on reading `src/auto4_base.{h,cpp}`, `src/auto4_lua.{h,cpp}`, `src/auto4_lua_assfile.cpp` and the wx-free compile results from CI (21 of 25 candidate files already compile without wx; only the three Lua host files fail now). Nothing below has been compiled.

## What we found

- **A headless Lua runtime already exists.** `automation/tests/aegisub.cpp` builds `aegisub-lua`, an executable that links only libaegisub (no wx) and runs Lua with the library modules (`lfs`, `re`, `unicode`, `include`). It does not provide `LuaAssFile` or the `aegisub.*` API, but it shows that the Lua state, module loading and script reader are not the problem.
- The wx coupling in the host is of five kinds:

| Kind | Where | Examples |
|---|---|---|
| Project/editor state through `agi::Context` | `auto4_lua.cpp`, `auto4_base.cpp` | active line, selection, `c->ass`, paths, subtitle filename, status bar |
| Video, audio, timing | `auto4_lua.cpp` | `frame_from_ms`, `ms_from_frame`, `video_size`, `keyframes`, `project_properties` video fields, `get_audio_selection` |
| Messages and logging | both | `wxLogWarning`, `wxLogError`, `wxMessageDialog` (trust prompt for scripts referenced by a subtitle file) |
| Strings | `auto4_lua.h`, assfile | `wxString` in `LuaAssFile::ProcessingComplete`, macro display/help, `get_wxstring`/`check_wxstring` |
| Widgets | `auto4_lua_dialog.cpp` (79 wx uses), `auto4_lua_progresssink.cpp` (21), `auto4_base.cpp` (`wxMemoryDC` text extents, config dialogs, `DialogProgress`) | script dialogs, progress window |

## Proposed split

Two layers, built from the existing files.

**`auto4_core` (no wx)**: `LuaAssFile`, Lua state and script loading, the `aegisub.*` function table, macro/filter registration as plain data, `ProgressSink` (already `agi::ProgressSink`), the dialog *model* (parsed control tree, results table), `Script`, `ScriptManager`, `ScriptFactory`, `LocalScriptManager`.

**`auto4_wx` (GUI, stays in Aegisub; Subbl adds `auto4_qt`)**: `LuaCommand` (a `cmd::Command`), widget creation from the dialog model, `DialogProgress`, `BackgroundScriptRunner` window, export-filter config dialogs, trust prompt dialog, clipboard.

## Interface the core needs

Replaces `agi::Context *` inside `auto4_core`. All strings are UTF-8 `std::string`.

```cpp
namespace Automation4 {
struct Host {
    virtual ~Host() = default;

    // Document (always present)
    virtual AssFile& Ass() = 0;
    virtual agi::Path& Paths() = 0;                    // Decode, MakeAbsolute, MakeRelative
    virtual agi::fs::path SubtitleFilename() const = 0; // empty if unsaved

    // Selection (macros)
    virtual AssDialogue* ActiveLine() const = 0;
    virtual std::set<AssDialogue*> SelectedLines() const = 0;
    virtual void SetSelection(std::set<AssDialogue*>, AssDialogue* active) = 0;

    // Messages (replaces wxLogWarning/wxLogError/message dialogs)
    virtual void Warn(std::string const&) = 0;
    virtual void Error(std::string const&) = 0;
    virtual bool Confirm(std::string const& title, std::string const& message,
                         std::string const& ok, std::string const& cancel) = 0; // trust prompt
    virtual void Status(std::string const&, int timeout_ms) {}

    // Services
    virtual std::string Translate(std::string const&) const { return msg; }
    virtual bool SetClipboard(std::string const&) { return false; }
    virtual bool TextExtents(AssStyle const&, std::string const&,
                             double& w, double& h, double& descent, double& extlead) = 0;

    // Optional capabilities. Default: "not available", exactly what Aegisub
    // already returns to Lua when no video/audio is loaded.
    virtual std::optional<std::pair<int,int>> DisplaySize() const { return {}; }
    virtual bool HasTimecodes() const { return false; }
    virtual int  FrameAtTime(int ms, agi::vfr::Time) const { return 0; }
    virtual int  TimeAtFrame(int frame, agi::vfr::Time) const { return 0; }
    virtual std::vector<int> Keyframes() const { return {}; }
    virtual std::optional<std::pair<int,int>> AudioSelection() const { return {}; }
    virtual double AspectRatio(int* type) const { return 0; }

    // Dialog and progress UI. Null = no UI: dialogs return "cancelled".
    virtual DialogRunner* Dialogs() { return nullptr; }
};
}
```

Notes:
- `Host` is a superset of what the grep found in the host files; the video/audio group has defaults so Subbl can leave it empty or implement it with page-slot times.
- The wx build adds `WxHost : Host` holding an `agi::Context*`, so Aegisub behaviour does not change.
- `TextExtents` is the same function fit-text needs in Subbl. Aegisub's wx version (`wxMemoryDC`) stays in the wx layer; Subbl implements it with Qt or FreeType.
- `ass_file.cpp` is already done (takes a display size instead of `Context`).

## Order of work (each step must keep the baseline CI green)

1. Add `auto4_host.h` and `WxHost`; no behaviour change.
2. `LuaAssFile::ProcessingComplete(wxString)` and macro display/help: `wxString` to `std::string`; convert at the `LuaCommand` boundary. Flips `auto4_lua_assfile.cpp` first.
3. Replace `wxLogWarning/Error` in the host with `Host::Warn/Error`.
4. Replace `Context` in the `aegisub.*` functions with `Host`.
5. Split `auto4_lua_dialog.cpp` into a dialog model (core) and widget creation (wx).
6. Split `auto4_base.cpp` and `auto4_lua_progresssink.cpp` along the line above; `LocalScriptManager` uses `Host`.
7. Build `auto4_core` plus an `aegisub-lua`-style executable that loads an .ass and runs a macro; compare with the same script in Aegisub.

## Pass/fail (adds to PLAN.md)

- The three Lua host files compile without wx flags (CI check already exists).
- `aegisub-lua` plus `auto4_core` link with no wx symbols.
- One macro (for example the bundled `cleantags-autoload.lua` or a test macro) gives the same output headless and in Aegisub on the same file.
- Video/audio functions return nil without errors headless.

## Risks

- `auto4_lua_dialog.cpp` is 580 lines of mixed model and widget code; this is the largest step and the most likely to need a different split than drawn here.
- Lua strings crossing as `wxString`/UTF-8 in many places; `check_wxstring`/`get_wxstring` helpers are used widely.
- Translation extraction: strings moved from `_()` to `Host::Translate` or `subbl::translate` are not found by Aegisub's string extraction (already noted for `host_hooks`).
- Threading: `LuaThreadedCall` and `Main().Async/Sync` assume a wx event loop; the headless host needs a main-thread runner.

## Progress and finding after steps 1 to 4 (CI-verified)

Done: `Host`/`Services` interfaces and `WxHost`; `LuaAssFile` is wx-free and compiles in the wx-free check; the `aegisub.*` functions and the macro run/validate/is-active code in `auto4_lua.cpp` go through `Host`/`Services`. 23 of 25 candidate files compile without wx; the baseline Aegisub build and its tests still pass.

Step 4c ("move `LuaCommand` and `LuaThreadedCall` into a GUI file") turned out not to be a file move:
- `Script::GetMacros()` returns `cmd::Command*` throughout `auto4_base.h` (`Script`, `ScriptManager`, `UnknownScript`), and `LuaScript` registers and unregisters macros with `cmd::reg/unreg`. The command system is the macro abstraction.
- `LuaThreadedCall` runs the Lua function inside `BackgroundScriptRunner`, which is a wx progress dialog. Running a script needs a `Host` method for background execution (`LuaProgressSink` and the dialog model are part of the same split).

So the remaining work is a design change, not mechanical: a core `Macro` type independent of `cmd::Command`, a registration callback, and a background-run hook, plus the dialog/progress split (steps 5 and 6).

### Alternative: a lean core host in Subbl
Because `LuaAssFile` and the `aegisub.*` functions are now wx-free, Subbl could skip refactoring Aegisub's `Script`/`ScriptManager`/`cmd` machinery and write a small new host: load a script, register macros and filters as plain data, run `process_macros` with a `Host`, and reuse `LuaAssFile` and the API functions as they are. Aegisub keeps its own host untouched. Cost: a few hundred new lines, plus keeping the shared pieces in step with upstream. Benefit: no risk to Aegisub's behaviour and no need to move the command system.

## Result: the lean host was built and passes CI

Decision: write a lean headless host for Subbl and leave Aegisub's `Script`/`ScriptManager`/`cmd` machinery alone. Built as `subbl-lua` (`src/subbl_lua.cpp`, meson target `subbl-lua`, `build_by_default: false`), verified on GitHub Actions (run 47214212073, green).

What it contains:
- The wx-free API moved out of `auto4_lua.cpp` into `src/auto4_lua_api.{h,cpp}` (`FillApi`, `SetHost`, `DefaultServices`, clipboard, frame/ms, keyframes, and so on). Aegisub links the same file, so there is one implementation.
- `HeadlessHost` (document, selection, undo counter), `ConsoleServices` (warnings to stderr), macros stored as plain data (`luaL_ref`), a Lua prelude that stubs `aegisub.progress/debug/log`, and a plain ASS reader/writer.
- CLI: `subbl-lua --list <script> <include dir>` and `subbl-lua <in.ass> <script> <macro> <out.ass> <include dir>`.

CI checks (all pass):
- Aegisub baseline build and its 376 tests are unchanged.
- `--list` finds both test macros.
- `Uppercase` turns `Hello world` into `HELLO WORLD`, keeps `\N` and the styles.
- `Probe` shows video size, frame conversion and audio selection as `nil`, the filename, and 2 selected lines, with no errors.
- `ldd` shows no wx and `nm` finds 0 wx symbols in the binary.

Bugs the spike found (worth remembering for the real core):
- Anything that uses `LOG_D` needs `agi::log::log` and `agi::dispatch::Init` set up at start-up; `subbl-lua` crashed on `lua_close` (Lua object finalizer logs) until `main` created them.
- `agi::fs::path` has explicit construction from `std::filesystem::path`.
- Shared wx-free code must be in the aegisub source list as well as the new target, or the Aegisub link fails.

Still open:
- `auto4_base.cpp` and `auto4_lua.cpp` still need wx (23 of 25 candidates compile without it). Only matters if Aegisub's own host is ever to be wx-free.
- Dialog callbacks (`aegisub.dialog.*`) are untested in a real Aegisub build, and the headless host has no dialogs.
- `translate()` strings are not picked up by Aegisub's extraction.
- `SetDefaultServices` is registered by a static object in `auto4_host_wx.cpp`; make that explicit.
- Filters (export-time scripts), configuration dialogs and progress reporting are not in the lean host yet.
