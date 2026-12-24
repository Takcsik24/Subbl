# Aegisub compatibility audit of the Qt shell (6 December 2026)

Checked against Aegisub source (`video_display.cpp`, `video_box.cpp`, `base_grid.cpp`, `subs_edit_ctrl.cpp`, `command/grid.cpp`, `command/video.cpp`, `default_hotkey.json`, `default_config.json`).

## Matches Aegisub
- Zoom drop-down: 12.5% to 300% in 12.5% steps, editable, text format `%g%%`.
- Default zoom option 7 = 100%; Set Zoom 50/100/200; Reset Pan.
- Middle-button drag pans.
- Shift+Enter inserts `\N`, or `\n` with the Soft Line Break option (added).
- Unsaved-changes dialog (Yes saves, No discards, Cancel stays).

## Differs, not intended (fix proposed)
1. **Enter in the edit box.** Aegisub runs `grid/line/next/create`: on the last line it creates a new line (same style, start = previous end, default duration) and moves to it. Ours stops at the last line.
2. **Ctrl+wheel.** Aegisub's default (`Ctrl Scroll Action` = 2, ZOOM_VIDEO) zooms the content inside the pane around the mouse (multiplicative, 1 ± 0.125 per notch); Reset Pan returns to fit. Ours changes the window zoom (resizes the pane in 12.5% steps), which in Aegisub is the plain-wheel action (SCALE_VIDEO).
3. **Zoom limits.** Aegisub clamps window zoom to 12.5%–1000%; ours stops at 300%.
4. **Hard space.** Aegisub inserts `\h` on Ctrl+Shift+Space (Alt+Space on macOS). Not implemented.
5. **Zoom hotkeys.** Aegisub binds `video/zoom/in` and `video/zoom/out` to Ctrl+KP_Add and Ctrl+KP_Subtract. Ours has the actions but no default shortcuts *(verify)*.

## Differs, deliberate (needed for tall comic pages) — keep unless you say otherwise
- Plain wheel scrolls the pages (Aegisub: resizes the video box). Scroll step is an extra option (Aegisub has none).
- Shift+wheel scrolls horizontally (Aegisub: pans 5 px per notch).
- Pages stack vertically with spacing, and the screen has scroll bars (Aegisub shows one frame).

## Not verified
- Undo/redo selection restore versus Aegisub's undo stack *(verify)*.
- Tab in the edit box moves focus in Aegisub; ours not checked.
- Grid wheel step (Aegisub: 3 rows, Shift = a page) versus the Qt table default.
