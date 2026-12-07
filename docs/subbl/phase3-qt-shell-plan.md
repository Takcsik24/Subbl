# Phase 3 plan: minimal Qt shell on the Subbl core (draft 1, 4 December 2026)

Scope (requirements section 16): pages panel, screen with libass overlay, grid, edit box, plus the file handling needed to use them. No bubbles tools, visual tools, fit text, warnings or automation menu yet; those are phases 4 to 6.

## 1. What we start from

Done and tested in CI (wx-free): ASS model, parser and writer that keeps unknown data, project file (`.subbl`), page layout and hidden time slots, bubble serials, TXT export, headless Lua host (`subbl-lua`). The libass provider (`subtitles_provider_libass.cpp`) is also wx-free; it draws into a plain `VideoFrame` (pixel vector, width, height, pitch) and sets frame and storage size to the frame size.

Not done: no Qt code exists, no `Document` (undo, selection) outside the wx `SubsController`, and the phase 1 spikes on rendering are still open (tall strips, different page sizes, `\an7` and `\an5` behaviour, `LayoutRes`). Those spikes decide how the screen is built, so they come first.

## 1a. Render spike outcome (step 3.0, done)

The page renderer must render from a per-page copy of the script header (`PlayResY` set from the page aspect) because naive rendering stretches pages of other sizes; shapes must start at 0,0 to centre on `\pos`; wrap width is controlled by per-line margins; whole tall strips render in a few milliseconds, so no chunking. Details: `spike-render/RESULTS.md`.

## 2. Decisions (confirmed 4 December 2026)

1. **Same repo and meson build.** The Qt app is a new executable `subbl` in this repository. The wx Aegisub target stays as the reference and for compatibility tests until phase 6; nothing is deleted before that. (Recommended.)
2. **Qt version.** Minimum Qt 6.4 (what Ubuntu 24.04 packages, I believe; to verify in CI), so CI can use apt. Windows and macOS CI would install Qt separately. Qt PDF is needed only for PDF input and can come later.
3. **Translations.** Keep Aegisub's gettext `.po` catalogues for now through a `tr()` wrapper; decide on Qt Linguist later. Nothing is lost by waiting.
4. **Build flag.** `-Dsubbl_qt=enabled|disabled|auto`; default `auto` so the existing wx builds are unaffected when Qt is missing.

## 3. Architecture of the shell

- **Core library target.** Today the wx-free files are listed separately for `subbl-lua`, `subbl-core-test` and Aegisub. Step 3.1 makes one static library `subbl_core` and links all of them to it.
- **`Document` (core, wx-free).** Holds the `AssFile`, the preserved ASS data, the `Project`, selection and active line. Undo and redo by snapshots of the `AssFile`, the way Aegisub does it. Change notifications are plain callbacks (what changed: text of line, lines inserted or removed, styles, everything); the Qt layer turns them into signals. Commit descriptions are the undo menu text.
- **`PageRenderer` (core, wx-free).** Input: document, page index, scale. Output: BGRA overlay for that page at its real pixel size, using the page's slot time. One renderer per visible page; results cached and invalidated by the change notifications.
- **Qt layer.**
  - Screen widget: draws the page image, then the overlay. Single pages fit or zoom; strips scroll continuously over stacked pages from `PageLayout` offsets.
  - Pages panel: `QListView` with thumbnails, loaded in the background and cached into the project.
  - Seek bar: custom slider, position as a share of pages, markers at page, strip and chapter boundaries.
  - Grid: `QAbstractTableModel` over `Document`, columns #, Style, Text.
  - Edit box: `QPlainTextEdit` with the commit rules from section 6 of the requirements (Enter commits and moves on, Shift+Enter `\N` (as in Aegisub), auto-commit).
  - Menus follow the Aegisub names and order; only the File, Edit, Subtitle (subset), View and Help entries that already have core support are enabled, the rest are present but disabled.
- **Image input.** PNG, JPEG, WebP and folders through `QImageReader` in this phase. CBZ (ZIP of images, the ZIP code exists) is a small addition. PDF later.

## 4. Steps and what proves each one

| Step | Content | Proof in CI |
|---|---|---|
| 3.0 (done) | **Render spike, headless.** Results in `spike-render/RESULTS.md`. Render an ASS to a bitmap for pages of different sizes; check `LayoutRes`, `\an7` drawings away from the origin, `\an5` wrapping under `WrapStyle: 0`; time a tall strip (for example 800 x 20000 with blur and clip). | Test program prints sizes, timings and pixel checks; fails on wrong placement. Results written to the requirements risks list (items 2 to 4). |
| 3.1 | `subbl_core` static library; `Document` with undo, redo, selection, notifications; `PageRenderer`. | Core tests: undo and redo round trips, notification counts, render cache invalidation. |
| 3.2 | Qt skeleton: main window with all panels empty, menus, toolbar; meson option and CI job installing Qt. | App starts and closes under `QT_QPA_PLATFORM=offscreen`; baseline build unchanged when Qt is off. |
| 3.3 | Open and save `.subbl`, import `.ass`; grid and edit box bound to `Document`; undo and redo. | QTest: type in the edit box, commit, undo, save, reload, compare the script text. |
| 3.4 | Pages panel, screen with overlay, scroll to the page of the selected line, seek bar. | QTest: select line N, expect the screen's page index and scroll position; pixel check that overlay pixels appear on the right page. |
| 3.5 | Qt Export dialog with Output format ASS or TXT and encoding; first usable build. | Export both formats from a test project and compare with the core functions. Done on `claude/qt-export`: `src/subbl/export.{h,cpp}` (Fix Styles, encodings, BOM, platform newlines), `ExportDialog`, File > Export Subtitles...; Clean Tags is listed but unavailable until the Lua host is in the Qt app. |

Phase 3 is done when a person can import an ASS, attach page images, edit text in grid and edit box, see the overlay update, undo, save as `.subbl`, reopen, and export ASS and TXT, with the QTests green.

## 5. Limits of how I can check this

I can build and run tests in CI, including Qt under the offscreen platform, but I cannot look at the window, and downloading CI artifacts such as screenshots is blocked in this environment. So layout, spacing, fonts and "does this feel right" need your eyes. Proposed checkpoints for you: after 3.2 (window layout against the prototype), after 3.4 (screen and pages behaviour) and after 3.5 (first usable build). I will describe what to look at and give a build command for each; a downloadable build per platform needs the packaging work of phase 6, so until then checking means building locally from the branch.

## 6. Risks

- Rendering spikes (step 3.0) may show libass needs workarounds for per-page `LayoutRes` or very tall strips; that would change the screen design, so it comes first.
- Snapshot undo on very large scripts can be slow or memory-heavy; measure in 3.1 with a 20,000-line script and switch to a delta scheme only if needed.
- Qt version differences between Linux apt, Windows and macOS builds; pin versions in CI.
- Lua automation will need the host to work on the live `Document` (selection, commits, undo points); the `HeadlessHost` interface already has these hooks, but dialogs (`aegisub.dialog`) need a Qt implementation in phase 6.
- Licences: Qt (LGPL, dynamic linking) and Qt PDF (check PDFium terms) before any distribution; unchanged from requirements section 15, item 8.
