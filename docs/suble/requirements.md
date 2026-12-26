# Suble: requirements specification (draft 1, 2 December 2026)

Concept based on the Aegisub subtitle editor. Items marked *(verify)* are assumptions that still need a test or a code check.

## 0. Guiding principle (applies to the whole project)

The primary consideration is to keep the code as compatible as possible with Aegisub's code and functionality, and to change only what is absolutely necessary. Before adding or changing a behaviour, check how Aegisub does it (source, default hotkeys, default config) and follow it. Anything that deviates must be a deliberate decision by the project owner, and anything not verified against Aegisub is marked *(verify)*.

## 1. Purpose and scope

A cross-platform editor for typesetting and translating comics, manga and webtoons. It keeps Aegisub's workflow and its ASS, libass and Lua automation compatibility, and replaces the video and audio parts with an image-based screen. Pages play the role that video frames have in Aegisub.

Platforms: Windows, macOS, Linux. Android is out of scope.

## 2. Technology decisions

| Area | Decision |
|---|---|
| UI toolkit | Qt 6 (C++), not wxWidgets |
| Text renderer | libass |
| Scripting | Aegisub-compatible Lua automation (LuaJIT with 5.2 compatibility, *verify*) |
| Core code | Reuse Aegisub's non-GUI libraries; extract the ASS model and automation host from GUI code (*verify* in code review) |
| PDF | Qt PDF (built on PDFium) |
| Other images | Toolkit decoders or small libraries (PNG, JPEG, WebP; CBZ as ZIP of images) |
| FFmpeg / ffms2 | Not used; may return later as an optional plugin |
| Audio, FFTW | Removed |
| Spell checking | Hunspell dictionaries kept |

Licence: check LICENCE and each source file before copying code; check Qt PDF and PDFium terms for the planned distribution.

## 3. Architecture

1. Core library (no GUI): project model, ASS script, page and strip layout, time slots, libass wrapper, text measurement, Lua automation host, spell checking, TXT export.
2. Qt application: menus, toolbars, Pages panel, screen, seek bar, grid, edit box, visual tools, dialogs, preferences.
3. Compatibility tests: real ASS files and Lua scripts that must give the same results as in Aegisub.

## 4. Project file

- One ZIP-based container with a custom extension.
- `script.ass`: canonical subtitle data as normal ASS text; the source of truth.
- `project.json`: page order, per-page size, strip layout, hidden time slots, chapter markers, editor state (zoom, selection, number-box toggle, linked-move setting).
- Page images, embedded or linked (user choice), plus cached thumbnails.
- Comic-specific data stays out of the ASS body, except bubble serial numbers, stored in the Effect field.
- Export as .ass gives a clean file any ASS tool can read. Importing an .ass creates a project; pages can be attached afterwards.
- The `YCbCr Matrix` header line and all unknown ASS header/section data are preserved unchanged.

## 5. Pages, images and strips

- **Per-page resolution:** each page stores its real pixel size and is rendered at that size. Measured in the render spike (`spike-render/RESULTS.md`): a page whose aspect differs from the script's PlayRes is stretched, so each render uses a copy of the script header with `PlayResX` unchanged and `PlayResY = PlayResX * page_height / page_width`, and the page size as frame size. `LayoutResX/Y` is not needed (no effect in libass 0.17.4). Scripts still see one script resolution; only the render copy changes.
- If all pages share a width, a shared `PlayResX` with per-page height is preferred. If widths differ, warn that position-based scripts may be inaccurate on some pages.
- **Hidden time slots:** page N covers a fixed slot (for example N to N+1 s); all lines on a page share it. Keeps the file valid ASS and scripts working. Times are never shown in the UI.
- **Webtoon and long strips (method A with C):** a strip is stitched into one tall page; the screen scrolls continuously over stacked pages and strips with no gaps; the seek slider maps to scroll position with markers at page, strip or chapter boundaries; selecting a grid line scrolls to its position.
- Inputs: PNG, JPEG, WebP, folders, CBZ, PDF (Qt PDF).

The current page (the one the pages panel, the seek bar and the snapshot commands follow) is the
page filling most of the screen. The pages are shown one under the other, so when they are zoomed out
several are on screen at once and the page merely touching the top edge is not the one being read.

## 6. Main window

Layout: Pages panel on the left (full height, thumbnails, scrollbar; fixed to the width of a
thumbnail — no handle to drag beside it, since room past the thumbnails is room taken from the
picture); menu bar (File, Edit, Subtitle, Screen, Automation, View, Help); toolbar (same background as menu bar); vertical visual tools bar left of the screen; screen with libass text over the current page or strip; seek bar under the screen (draggable slider with page markers, position as a share of total pages, 100% = last page); edit box; subtitle grid at the bottom.

Removed: audio waveform panel, horizontal zoom, vertical zoom, audio volume, play / play current line / stop buttons, current time and frame display, the box with time relative to the subtitle start and end.

Window icons: a dialog that sets an icon in Aegisub (`SetIcons(GETICONS(...))`) wears the same picture
in Suble: Attachments, Open Autosave, Fonts Collector, Export, Options, Spell Checker, Styles Manager,
Style Editor, Properties, Select Lines, Styling Assistant and Translation Assistant. Aegisub's other
dialogs, as Select Color, show no icon on Windows; Suble's keep the program's icon, as Qt gives every
window one and taking it off means working round Qt's own window icons (the owner's choice).

### Toolbar (in order)

New subtitles, Open a subtitles file, Save the current subtitles, Zoom image in, Zoom image out, Open the styles manager, Open script properties info, Open fonts collector, Open automation manager, Open styling assistant, Open translation assistant, Open spell checker, Configure Aegisub, Cycle through tag hiding modes.

The main toolbar keeps `default_toolbar.json`'s order and its separators (the empty entries there) between the groups that are left: New, Open, Save | Zoom in, Zoom out | Styles Manager, Properties, Attachments, Fonts Collector | Automation | Styling Assistant, Translation Assistant, Spell Checker | Options, tag hiding. The timing group goes entirely, and with it its separator. The separators are drawn as a line a third of the way from the window's colour to its text's, plain in a light theme and a dark one as Aegisub's native ones are; Qt's Windows 11 style draws its own in the window's colour made 14% darker, which is barely there on a light window and not there at all on a dark one. Each button wears the picture Aegisub's own command gives it (`CMD_ICON`), out of the pictures `respack` packs into the program from `src/bitmaps/button`, so the two bars read alike; the name is the tooltip, as it is there. The visual tools, the vector clip's own bar and the perspective tool's bar take their pictures the same way. So do the menus: Aegisub's show beside an entry the picture its command wears, for a plain command only -- a toggle or radio entry shows none whatever its command wears (`menu.cpp` `AddCommand` sets the bitmap for `wxITEM_NORMAL` alone) -- so every menu entry here shows what Aegisub's menu shows for the command of the same name, the renamed Screen entries what the Video commands they were show (`video/open`, `video/close`). An entry Aegisub's menu shows without one shows none here: Paste Lines Over, Check for Updates, and Detach Screen, which is Aegisub's Detach Video, a toggle. The perspective tool's set is not in Aegisub's own tree -- the tool comes from arch1t3cht's branch, and so do its pictures -- and the one \org button that cycles wears the picture of the mode it is on. A button whose picture is missing says its name instead, so nothing goes missing from a bar for want of one. The main toolbar's picture size is the person's ("Toolbar Icon Size", Aegisub's own option, 16 by default); the tools beside the screen keep theirs, as Aegisub's do. The edit box's own buttons -- bold, italics, underline, strikeout, the font name and the tick that moves to the next line -- wear their commands' pictures too, which Aegisub draws at 16 (`subs_edit_box.cpp` `MakeButton`) and says no more about. Suble gives those a size of their own, "Edit Bar Icon Size" under the toolbar's on the General page (16 to start with, as Aegisub draws them), and each button is square, as Aegisub's are -- its are the bitmap with the native border round it -- and as large as the button's own style wants to be round a picture that size, since a button too small for its picture does not shrink the picture but cuts it off; Aegisub's "Toolbar Icon Size" stays the main toolbar's business alone, there as here. The four colour buttons wear Aegisub's `AB` pictures, each showing the part of the letters its colour paints; the colours of the line in hand are in the tooltip, where the picture cannot say them.

### Menus

File, Edit, Subtitle, View, Automation and Help keep all functions that do not need audio, video, time or frames. The Timing and Audio menus are removed. Karaoke functions are removed.

File menu: New Subtitles (Ctrl-N), Open Subtitles... (Ctrl-O), Open Subtitles with Charset..., Open Autosaved Subtitles..., Save Subtitles (Ctrl-S), Save Subtitles as... (Ctrl-Shift-S), Export Subtitles..., Recent, Properties..., Attachments..., Fonts Collector..., New Window, Exit (Ctrl-Q). Open Subtitles from Video is removed. Export Subtitles... opens the Export dialog (section 12), which also offers TXT as an output format. The toolbar and the screen controls have no export button.

Edit menu: Undo, Redo, Cut Lines, Copy Lines, Paste Lines, Paste Lines Over..., Find... (Ctrl-F), Find Next (F3), Find and Replace... (Ctrl-H) — the find tools where Aegisub keeps them.

Subtitle menu: Styles Manager..., Styling Assistant..., Translation Assistant..., Spell Checker...; Insert Lines, Duplicate Lines, Delete Lines; Join Lines; Sort All Lines and Sort Selected Lines (both submenus), Swap Lines, Select Lines..., Select All Lines — Aegisub's own order, without the entries that need video or karaoke. Aegisub sorts by start time and by end time; in Suble those are one entry, By Page, since a line's times are the page it is on. The other four, By Style, By Actor, By Effect and By Layer, are Aegisub's.

Screen menu (was Video): Open Image(s), Close Image(s), Recent; Detach Screen; Set Zoom; Reset Screen Pan. Removed: Use Dummy Video, Show Video Details, all timecode entries, keyframes section, Override AR, Show Overscan Mask, Jump to entries.

Screen context menu (right-click): Add bubble (shape submenu), Add text for bubble; Save PNG snapshot, Copy image to Clipboard; the same two "(no subtitles)" and "(only subtitles)"; Reset Screen Pan. "Copy coordinates to Clipboard" is removed.

### Finding, replacing and selecting

- `suble::SearchReplaceEngine` (`src/suble/search_replace.{h,cpp}`) is Aegisub's
  `search_replace_engine.cpp` without wx: the matching is its own, down to the ICU regular
  expressions, the case folding and the accessor that skips override tags, and so is the order of the
  search — on from the caret, through the file and round to the line it began on. What changes is how
  it reaches the editor: Aegisub walks its context and two selection controllers, while here the
  document is handed in and the caret of the edit box comes and goes as a pair of byte offsets, so the
  core can be tested without a window. Aegisub's message boxes become what the status bar says.
- Find... and Find and Replace... are one dialog (`search_dialog.{h,cpp}`), as Aegisub's templated
  `DialogSearchReplace` is, with the Replace field and its two buttons left out of the Find one. Both
  keep what was last looked for and the option boxes, under `tool/search_replace/*`.
- Select Lines... (`select_lines_dialog.{h,cpp}`) is Aegisub's `dialog_selection.cpp`, kept modeless
  as the Find window is, so the lines can be looked over while it is open: Matches or
  Doesn't Match with Match case, the three modes (Exact, Contains, Regular Expression), the field to
  look in, whether dialogues or comments count, and the four actions (set, add, subtract, intersect),
  saved under `tool/select_lines/*`.
- Sorting is `AssFile::Sort` with Aegisub's own comparators, through `Document::SortLines`, which
  keeps the lines that were selected selected wherever they land.

### Edit box

All functions kept except the time and frame radio buttons and the longest-line character count. Enter commits and moves to the next line. Auto-commit is on by default. Shift+Enter inserts `\N` (as in Aegisub; Aegisub's "Shift+Enter adds \n" option may be added later). Double-click selects the whole text. Ctrl+Z / Ctrl+Y undo and redo.

The controls around the box are Aegisub's (`subs_edit_box.cpp`), minus the three left out on the
owner's list — the Start, End and Duration boxes, the Time/Frame choice and the character counter, all
of which need timings Suble has not got:

- Comment, Style (with its Edit button, which opens the Styles Manager's editor on the line's style and
  applies through the same `suble::ApplyStyle` the manager uses, so the style's own script line is
  rewritten and the pages re-render), Actor and Effect. Aegisub opens that editor modally
  (`DialogStyleEditor::ShowModal`); Suble's dialogs are modeless, so pressing Edit again raises the one
  already open, as the spell checker and the Styles Manager do.
  Every one of them is set on all the selected lines at once, under Aegisub's own undo descriptions
  ("comment change", "style change", "actor change", "effect change").
- Layer (0 to 999, as Aegisub's spin control) and the three margins (Aegisub clamps a typed margin to
  -9999 to 99999).
- The tag buttons: bold, italics, underline and strikeout (`\b`, `\i`, `\u`, `\s`), the font button
  (`\fn`, `\fs`, `\b`, `\i`, `\u`) and the four colour buttons (`\c`, `\2c`, `\3c`, `\4c`, with the
  matching alpha tags). They work on the text cursor exactly as Aegisub's `edit/style/*`, `edit/font`
  and `edit/color/*` commands do: the state comes from the line's style and the tags before the cursor,
  the tag is written into the override block at the cursor (or a new one), and over a selection the
  opposite tag closes it at the far end. The port lives in `src/suble/tag_edit.{h,cpp}`, which is
  Aegisub's `parsed_line`, `normalize_pos`, `update_lines` and `toggle_override_tag` without wx.
- The tick button (`grid/line/next/create`) and Show Original, which is kept in the settings and
  restored at startup, as Aegisub keeps `Subtitle/Show Original`. With it come Aegisub's Revert, Clear,
  Clear Text and Insert Original buttons under the box.
- Aegisub's colour buttons are fixed icons; with no icon set yet, Suble's show the colours of the line's
  own style.
- How the panel gives way is Aegisub's, which squeezes nothing. One row and one row only moves: the
  button row goes up beside the fields when there is room for both and drops back when there is not
  (`subs_edit_box.cpp` OnSize, with its two different tests, which is what keeps the row from flicking
  as the panel is dragged); Show Original is at the end of that row and goes with it, and the actor and
  the effect stay on the style's row, as `top_sizer` has them. Each row then keeps the width its own
  controls need: the boxes with a proportion (style, actor, effect) give way to nothing, every other
  control keeps the size it was given, and what is left past the panel's edge is simply not drawn, as a
  wx sizer leaves it. The panel therefore asks for no width of its own and can be dragged as narrow as
  the person likes.

### Subtitle grid

- Columns: #, Style, Text, plus optional columns that do not need time. Start, End and CPS removed.
- All functions kept except those needing audio, video, time or frames.
- Selecting a line scrolls the screen to its page; Enter moves the selection to the next line.
- A warning mark shows on lines with problems (section 11).
- Right-click menu: Insert (before), Insert (after), Duplicate Lines, Swap Lines, Join (concatenate), Cut Lines, Copy Lines, Paste Lines, Paste Lines Over..., Delete Lines, plus the Suble additions. Comment Lines, Set style, Set actor are not included.
- Paste Lines Over... has checkboxes: Comment, Layer, Style, Actor, Margin Left, Margin Right, Margin Vertical, Effect, Text.

## 7. Visual typesetting tools

Kept, with Aegisub's shortcuts: Standard mode; Position (A); Drag subtitles (S); Rotate Z (D); Rotate X/Y (F); Perspective quad (G) with second quad, lock switching, 3D grid, `\org` mode; Scale X/Y (H); Clip rectangle (J); Clip vector (K) with control-point editing, line/bezier append, convert, insert/remove point, freehand and smoothed freehand.

In Standard mode double-click adds bubbles; setting a position by double-click stays with the Drag tool, which Aegisub gives it too. The drag tool moves a bubble together with its text when linked move is on.

Every line has a handle, whether or not it carries `\pos`: Aegisub's `GetLinePosition`
(`visual_tool.cpp`) falls back to the place the alignment and the margins put the text, and dragging
such a line writes `\pos` where it lands, as its drag tool does.

The tools reach past the pages. Aegisub's display is the picture and nothing else, so its tools own every pixel of it; Suble's screen has room around each page, and a press out there is measured against the page nearest it, so a handle dragged off the picture can be taken hold of again and a position can be set outside the page, as Aegisub allows.

### What is built so far

- The bar holds Standard (A), Drag (S) and Scale (H), with Aegisub's own names, help text and
  shortcuts. Aegisub's Standard sets the position on a double-click; in Suble that adds a bubble, and
  positioning by double-click is the Drag tool's, which Aegisub gives it too
  (`VisualToolDrag::OnDoubleClick`): the whole selection moves by the step that puts the active line
  under the mouse, committed as "positioning". The other tools of section 7 are still to come.
- Everything a tool draws is clipped to its page. Aegisub draws straight onto the video, so nothing it
  draws can leave the picture; Suble's pages sit on a canvas with room around them and more pages
  beside them, and the perspective grid runs off towards its vanishing point hundreds of thousands of
  pixels out, so the page edge does the clipping the video frame does there.
- Drag draws Aegisub's own position feature on every line of the page that carries a `\pos` — the
  square with a cross from `visual_feature.cpp` (`DRAG_BIG_SQUARE`), filled as Aegisub fills them
  (`DrawAllFeatures`): the selected lines' in the line colour, the one being dragged in the pale
  highlight, every other line's in the orange one. What the tools draw follows the selection as well as
  the lines, so picking another line moves the colour and swings the scale guides onto it. A press on a feature grabs that line; a press anywhere
  else inside a bubble grabs the bubble. Either way the line is selected and dragged, and with Linked
  move on a bubble takes its text line with it. One drag is one undo step
  ("visual typesetting", as Aegisub names it).
- Scale works as Aegisub's does, and draws what Aegisub draws (`visual_tool_scale.cpp`): the 160 pixel
  guides with their feet, the two bars showing the current `\fscx` and `\fscy`, and the four round
  handles. The size follows the mouse, 1.25 percent to the pixel, and never goes below zero. For a
  bubble that is its width and height.
- Rotate Z (D) draws what Aegisub's does (`visual_tool_rotatez.cpp`): the ring round the point the
  line turns about with its six markers, the baseline at the current angle with a circle at each end,
  the line out to the text and the line under it, and Aegisub's triangle feature on the `\org` point.
  A drag turns the line about that point and writes `\frz`, with Ctrl snapping to 30 degrees; dragging
  the triangle moves `\org` on every selected line by the same step.
- Rotate XY (F) draws the grid and the three axes of `visual_tool_rotatexy.cpp`, projected the way
  Aegisub projects them (`gl_wrap.cpp` SetRotation: the point is sheared, scaled, turned about Z, X
  and Y, and thrown through a perspective 2500 units away; the turn about Y goes the way Aegisub's
  `glRotatef(y, 0, -1, 0)` takes it, which is also the way the quad's own `Vector3D::RotateY` in
  `perspective.cpp` takes it, so the grid and the text lean the same way). A drag writes `\frx` and `\fry` at twice
  the mouse step, Shift holds the larger axis and Ctrl snaps to 30 degrees. A grid line that would
  pass behind the viewer is cut at the near plane, as GL cuts it for Aegisub, instead of folding back
  over the picture. Each grid line is drawn
  as two halves that fade from full strength at the centre axes to nothing at their far ends, over a
  dimming of 0.9/15 a line outwards, as Aegisub's colour array gives it. The arrow tops are what
  Aegisub puts on the screen rather than what its array reads as: the vertices describe a strip round
  the back of each head but are drawn with `GL_LINES`, so three separate segments per axis are drawn
  and the fourth corner is never joined.
- Perspective (G) is arch1t3cht's tool, ported from his Aegisub fork (branch `migration06`,
  `visual_tool_perspective.cpp`), which is where it lives until it reaches upstream Aegisub; when it
  does, Suble moves to the upstream version. Its quad maths is `src/suble/perspective.{h,cpp}`, kept
  as the fork has it down to the two expressions dumped out of Mathematica, with `vector3d.{h,cpp}`
  taken in beside `vector2d`. The line's text box, which the quad is fitted to, is measured the way
  Aegisub measures it (`auto4_base.cpp` CalculateTextExtents: the system's own font metrics, here
  Qt's), and a drawing by the outline of its spline. A drag on a corner writes `\frx \fry \frz
  \fscx \fscy \fax \org \pos` and the split border and shadow (`\xbord \ybord \xshad
  \yshad`), each left off where it comes out at the style's own value. Ctrl moves the three other
  corners with the one dragged, Alt snaps it to the quad's diagonals, Shift holds it to one of the
  quad's own directions, and a quad folded over on itself is refused. The tool's own bar, below the
  tools as Aegisub puts it, holds the fork's four buttons: the surrounding plane, which of the two
  quads a drag holds still, the 3D grid (the rotate X/Y grid, scaled to the text's own height and
  centred on `\org`, exactly as the fork places it, so it goes through the same shear, scales and
  turns the quad's corners do and lies in the quad's plane: its two centre lines run towards the
  points where the quad's opposite sides meet), and the `\org` mode, which is one button cycling
  Center, No `\fax` and Keep.
  The surrounding plane is not a tag, so it is kept in the file's extradata under the fork's own key,
  `_aegi_perspective_ambient_plane`, and files pass between the two programs. The quad is never
  allowed to be flat: a line with nothing typed in it measures zero wide, and a quad with no width has
  diagonals that never meet, which turned its middle -- and the grid drawn around it -- into not a
  number. The fork already clamps those two measurements for the alignment shift, so the same clamp
  builds the rectangle. The settings are saved
  as Aegisub saves them (`Tool/Visual/Perspective/*`, all off and Center by default).
- Clip (J) is `visual_tool_clip.cpp`: a drag draws the rectangle, every corner is a feature that
  drags on its own with the opposite corner staying put, the rectangle is kept inside the page, and
  the rest of the page is shaded at the Shaded Area alpha. A line that already carries an `\iclip`
  keeps it, and then the shade is on the inside instead.
- The four colours the tools draw with are Aegisub's Colour/Visual Tools options, on the Colors page
  in its own "Visual Typesetting Tools" group, with "Shaded Area" in the group beside it, exactly as
  Aegisub's Colors page has them.
- Vector clip (K) is `visual_tool_vector_clip.cpp` with Aegisub's own spline: `src/suble_qt/spline.{h,cpp}`
  is `spline.cpp` with the coordinate translator taken out, since a Suble spline is already in script
  units, and `spline_curve.cpp` and `vector2d.cpp` are compiled as they are (`vector2d.h` needed one
  guard, as it used wx for a constructor Suble has no use for). The tool's own bar, below the tools
  as Aegisub puts it, holds its eight modes: drag the control points or pick several with a box; a
  line or a bezier appended where the shape is clicked; convert between the two, insert a point, take
  one away; freehand and smoothed freehand, which hand the tool back to Drag when the button comes up.
  A bezier shows its handles as squares on dashed lines and the shape itself is drawn with the page
  shaded outside it, or inside it for an `\iclip`. A rectangle `\clip(x1,y1,x2,y2)` is read as the
  drawing of that rectangle, exactly as Aegisub reads it.
- Detach Screen takes the screen with its tools bar, seek bar and zoom box into a window of its own,
  which is what Aegisub's `video/detach` does with the whole video box (`dialog_detached_video.cpp`).
  The entry needs pages open, as Aegisub's needs a video (`validator_video_loaded`), and it is a
  toggle: closing the window brings the screen back, and so does the entry. The window is named after
  what it shows, as Aegisub names it "Video: <file name>"; it opens at the size the screen had in the
  main window and can then be made as small as the person likes, which Aegisub has to work around in
  its own way; it is never opened larger than the display it is on; and it carries the program's
  hotkeys, which Aegisub's does by checking them on every key (Qt gives a window the shortcuts of the
  actions it holds, so the detached window is given them all). Being detached outlives both the pages
  and the session, as Aegisub keeps it in `Video/Detached/Enabled`: closing the pages puts the screen
  back in the main window but leaves the setting on, opening pages again detaches it by itself
  (`FrameMain::OnVideoOpen`), and the next run of the program starts detached once there is something
  to show. Where the window was left, and whether it was maximised, are kept the same way (Aegisub's
  `PersistLocation` on `Video/Detached`, which keeps the place but not the size). With no place saved
  yet (Aegisub's `Last/X` and `Last/Y` start at -1) the window is centred on the main window, and a
  saved place is brought onto the display the way `PersistLocation` brings it: the top left corner
  first, then the bottom right one as far as that does not push the top left one off again. A window
  wider or taller than the display -- which a zoom can ask for -- therefore opens at the display's own
  top left corner.
- The detached screen fills its window and what is in it follows the window's size, which is Aegisub's
  "free size" display: `video_box.cpp` gives the detached display the whole window
  (`Add(videoDisplay, isDetached, isDetached ? wxEXPAND : 0)`), `UpdateViewportSize` takes the client
  size for the viewport and `PositionVideo` fits the picture into it, both ways, so a larger window
  shows a larger picture. It is the pages' width that is fitted, since pages are as tall as they like
  and scroll, and unlike the docked fit this one is not an option and is not held to 100%: the window
  is the picture's own frame now. The whole page is fitted into the window and the side that runs out
  first decides, as Aegisub letterboxes its frame: wider than the page the window leaves room to the
  left and right, taller than the page above and below, and the page the window is showing stands for
  Aegisub's one video frame. The zoom box follows the window rather than the other way about:
  `PositionVideo`'s free-size branch works the zoom out from the room there is
  (`windowZoomValue = content_height / vidH`, here the width against the widest page) and writes it
  into the box, so dragging the window's edge walks the zoom through values like 108.3%. A picture the
  person has zoomed themselves keeps the size it has while the window changes round it, which is what
  Aegisub's `preserveContentSize` does, and a content zoom (Ctrl+wheel) multiplies on top of the
  window's own zoom, so the picture can be zoomed past the window and scrolled, as it can docked.
  Setting a zoom works the other way round from the docked screen as well: it gives the *window* the
  size the picture wants, rather than a pane (`FitClientSizeToVideo`'s free-size branch grows the
  top-level window by the difference), both ways, as Aegisub asks for the video's size times the zoom,
  and never narrower than the row of buttons under the picture needs, since that row wraps to a second
  line when it is squeezed and the line it takes comes out of the picture. Detaching asks for that
  size straight away, so the picture keeps the zoom it had docked and the window is built round it:
  Aegisub's window opens at the size of its docked display, which is the video at its zoom, while
  Suble's docked screen is a pane of its own size with pages scrolling through it, so without this the
  window would open letterboxed and the first zoom step would snap it to the page's real size. What it
  is never given when it opens is a size larger than the display it opens on: a page can be larger
  than any display, and a window taller than the screen puts its own zoom box out of reach. Aegisub's
  opens at the size of its docked display, which the main window keeps within the display, so the
  question does not arise there. The picture is then letterboxed into the room there is, as the docked
  one is. A zoom asked for afterwards does grow it past the display, and on
  Windows the window has to say so itself: the desktop asks each window how large it may be made
  (WM_GETMINMAXINFO) and holds it to the work area unless the window answers otherwise, and Qt
  answers only for a window that has a maximum size of its own -- which costs that window its
  maximise button. So the detached window answers the desktop directly
  (`src/suble_qt/free_to_grow.cpp`, kept apart so that windows.h stays out of the rest of the
  program), raising only the size the window may be sized to: what a maximised window gets is
  left to the desktop, so maximising still fills the display and no more, and the smallest size
  stays Qt's to say.
  Aegisub's `FitClientSizeToVideo` just asks for the video's size at the zoom, so a large zoom makes
  the window larger than the display and the picture grows right along with it, and only the place
  the window opens at is held to the display. The window's top left corner is kept on the display
  through all of it (`PersistLocation`'s rule), so a window too large to fit sits in the corner with
  its right or lower side off the screen and can still be reached. A maximised window is the one case
  that is held to the display: its own bottom row -- the seek bar at the left, the zoom box at the
  right -- would otherwise be pushed off the screen with nothing on screen to bring it back. It is
  sized like any other window and stays maximised while it is: a zoom wanting less room brings it
  down to the picture, a zoom wanting more grows it back out to the display and no further. A window
  sized down out of maximised is still maximised as far as the desktop is concerned -- its title bar
  still offers to restore it -- so it is still the one held to the display; restoring it by hand
  gives an ordinary window, which grows past the display like any other. That is what Aegisub's window does, because wxWidgets'
  `SetSize` asks the desktop for a size and Windows gives a maximised window one without taking it
  out of maximised. Qt's `QWidget::resize` does not do that -- on a maximised window it records the
  size as that window's normal geometry and leaves the window where it is, which would shrink the
  picture inside a window still filling the display -- so the window of the desktop underneath is
  asked instead, which is the same call wx makes. Where a desktop refuses a size for a maximised
  window outright, the window leaves maximised to take one and is put back at the top left corner the
  maximised window had, the display's own.
  The window is never held at the width the row under the picture would like for itself: that row
  wraps to a second line when it is squeezed, the way it does in the docked pane, and the sizing
  passes give the window back the height the wrap took. Held there instead, a zoom down stopped
  early and left the picture standing in a window wider than it needed, with a zoom of the window's
  own working out in the middle of the steps -- 37.5%, 25%, 17.2% where the docked pane reads 37.5%,
  25%, 12.5%. The window still cannot be made narrower than a window can be made, so the smallest
  zooms are the picture's own rather than the window's.
  The window takes what it can of the room a zoom asks for and the picture then fills it again, so
  the box says what the window gave and not what was asked for: from a window brought down to
  87.5% a step up asks for 100%, the window goes back out to the size it can have, and the box
  reads the 90.5% that fills it. Only where the window had nothing left to give -- maximised and
  already filling the display, or as narrow as the row under the picture allows -- does the
  picture take the zoom and run past the window, scrolling and panning, exactly as the docked
  picture runs past a pane that has taken all the room there is. So the window grows first and
  the picture after, which is the order the docked screen works in. Whether the window gave
  anything is read from its own measure in the direction the fit hangs on -- the width where the
  widest page is being fitted across, otherwise whichever way the page runs out of room in first.
  The window is asked rather than the room inside it, because a zoom brings scroll bars in and out
  by itself and that moves the room about without the window having given a thing; and only that one
  direction counts, because a window that narrowed to a picture short of height is no nearer to
  showing the zoom than it was. It is then a picture sized by
  hand, and the window stops saying how big it is until the person sizes the window themselves or
  Reset Screen Pan hands it back (Aegisub's `reset_pan`), which also means the window's own
  resize event, arriving once the desktop has thought about it, cannot undo the zoom.
  Where the window did give room, the number shown is worked out from that room, as Aegisub's is.
  There the display is added to the box with `wxEXPAND` and fills the window,
  `FitClientSizeToVideo` asks the top level window for `video size * zoom` and then gives the
  display only what the window really gave (`SetClientSize(cs + top->GetSize() - oldSize)`), and
  `PositionVideo` works the zoom out afresh from that client size --
  `windowZoomValue = content_height / vidH` -- and writes it into the box. That is why a detached
  window's box reads 90.5% or 108.333% rather than a step off the list. Aegisub's maximised window
  is capped at the display as well -- the desktop will not size a maximised window past it -- and
  there Aegisub stops: `SetClientSize` gives the display the nothing the window gave, and the box
  falls back to the zoom already on show. Suble grows the picture instead, which is the one place
  the detached screen is deliberately not Aegisub: it is the docked screen's own behaviour once
  its pane is full, and the owner asked for the two to agree. The content zoom, Ctrl and the wheel
  (`contentZoomValue * (1 +/- 0.125)`), magnifies the picture at any size without touching the box,
  and Reset Screen Pan undoes both it and a zoom the picture is holding. The fit that the docked
  screen does (Fit widest, which only ever zooms out and stops at 100%) is left out of all this.
- "Aligning the widest image to the screen automatically" governs the detached window as well as the
  docked one: the window's size at a zoom, and the zoom it works out from its own size, both come
  from the widest page, as `ScreenWidget::FitScale` works from `WidestPage`. So the window keeps one
  width through all the pages and a narrower page sits inside it, rather than the window jumping
  about as the pages go by. The height stays the page's own, so the window still comes down for a
  short page. With the setting off it is the page on show that decides, whole, the way Aegisub
  letterboxes its frame.
- The steps themselves are Aegisub's: the box lists `i * 12.5%` for i in 1..24 (`video_box.cpp`), a
  zoom picked from that list is exactly `(index + 1) * 0.125`, and Zoom In and Zoom Out, like the
  wheel over the picture with the default Scroll Action ("Resizes the video box"), add or take 0.125
  from the zoom there is now, without rounding onto the list -- so a step from a window's own 90.5%
  lands on 103%, not 100%. `SetWindowZoom` clamps the result to 12.5%..1000%. The number the detached
  window shows is worked out from the room the window gives the picture
  (`windowZoomValue = content_height / vidH` in `PositionVideo`), which is why it reads 90.5% or
  108.333% rather than a step off the list.
- The height the screen gives up when it is detached goes to the subtitle grid, not to the edit panel,
  because in `frame_main.cpp` the grid is the only one of the three with a proportion and takes
  everything left over. Attaching it again puts the two back where they were.
- A zoom step leaves the zoom it starts from, even where that zoom sits a hair off a step: the
  detached screen's comes from the room the window gives the picture, so it is 37.54% rather than
  37.5%, and rounding back onto the step below would hold the picture at that one size for ever.
- Fit widest gives way only to a zoom the person asks for that the pane cannot take -- judged by the
  room the pane ended up giving the picture, not by the sum beforehand, which is a pixel or two out
  when what sits round the picture changes with the size and would start zooming a step early. Pages opened in a window too
  small for the zoom it happens to be at are still fitted, which is what the setting is for. Until then the pane grows with the zoom and
  the widest page keeps fitting it; past it the picture is the only thing left that can grow, so it
  runs past the pane and scrolls, as Aegisub's does, and stepping back down to a zoom the pane can
  take fits the widest page to it again. It used to pull every zoom back to the pane's own width, and
  never past 100%, so zooming in did nothing at all once the pane was full.
- "Aligning the widest image to the screen automatically" governs the detached screen as well: with it
  on the page's width fills the window and the page scrolls below, as it does docked; with it off the
  whole page is fitted in and the side that runs out first decides, the way Aegisub letterboxes its
  frame into a free-size display. The window is asked for the page's whole size at that zoom either
  way; a page is far taller than it is wide, so that height is often more than any display has, and
  the window is held to the display rather than asked for less, so that a zoom down still shortens
  the window to the page while a zoom up never puts the window's own bottom off the screen. It may
  still be made wider than the display, as Aegisub's may. The window is never asked for a size it
  would refuse either, since the refusal comes back as a resize of its own and would be taken for the
  person reaching for the window's edge. Either way the picture goes back to
  filling the window whenever the window could take the zoom, a window that cannot grow included:
  nothing else would put it back, since a window that does not change size sends no resize for the
  fit to follow. Where the window could not take it -- it is maximised, as large as the desktop will
  have it, or as small as what sits under the picture allows -- the picture takes the zoom instead,
  larger than the window or smaller, rather than being pulled back to a size nobody asked for, and it
  keeps it until the person reaches for the window's edge; the resize the desktop sends back for that
  very zoom is not mistaken for that. A picture zoomed by hand with Ctrl and the wheel keeps its size
  through both, as Aegisub's `preserveContentSize` does, until Reset Screen Pan.
- How the screen behaves when the window changes follows Aegisub's docked video display: it keeps the
  size it was given and the panes around it take the change (`video_display.cpp` sets the display's
  minimum and maximum client size to the same thing and lays the parent out again; in `frame_main.cpp`
  the video box is proportion 0 in both directions, the edit box takes the width left over and is as
  tall as the video, and the grid takes all the height left over). Where Suble parts company: when the
  window has no room for that size the picture is not shrunk either: the edit panel gives its width
  up, down to nothing at all, and what still does not fit is reached with the scroll bars, so the way
  to make the window smaller is to zoom out — which is what Aegisub leaves you with too. A splitter
  will not take a child below its own smallest size, and an explicit minimum can only raise that, so
  the edit panel's width and the grid's height are left out of the reckoning (`QSizePolicy::Ignored`)
  and their contents are clipped, which is what wx does to Aegisub's edit box when the sizer runs out
  of room. The one
  place Suble keeps its own counsel is before any image is open, where the screen has no picture to
  crop and leaves the edit panel the room it asks for.
- What the edit panel and the grid may not go below is what they say they need, as Aegisub takes the
  edit box's own fitted size for its minimum (`subs_edit_box.cpp`: `SetMinSize(GetSize())`) and gives
  the grid none at all. That minimum is kept whenever the pane sizes itself — pages opened, a zoom
  step, the window resized — and the picture is cropped by the pane rather than taking the room;
  dragging the splitter is the person's own doing and may push the panel right out of the window, as
  Aegisub's splitter lets them. What the pane was asked for is remembered either way, so a wider
  window gives the picture its size back.
- A drag re-renders the page it is on, so the screen renders each page's subtitles at the size it is
  shown at rather than at the page's own size, keeps each page's scaled bitmap, throws away only the
  overlay of the page that changed, and thins the moves to twenty-five a second, with the last one
  applied when the button comes up. A snapshot still renders the page at its own size.

## 8. Layers

ASS layers are kept: higher layers draw on top. Bubbles start on layer 0, their text lines on layer 1. The layer field accepts negative values.

## 9. Bubble system

- **Add bubble:** double-click on empty space in Standard mode, tool button with shape picker, or right-click menu. Shapes are predefined ASS drawings (rectangle, rounded rectangle, oval, speech bubble with tail, thought bubble, shout burst, caption box).
- A bubble is a normal line: layer 0, `\p1`, `\an7`, `\pos` at top-left, white fill, black outline. Resize with the Scale tool (`\fscx`, `\fscy`).
- **Serial number:** one sequence across the whole project, in the Effect field: `bubble N` for the shape, `text N` for its text line. Karaoke templates are not supported with this prefix.
- **Add text for bubble:** double-click a bubble or right-click menu. Adds a layer 1 line with `\an5`, centred, same number. If the bubble already has one, that line is selected.
- **Number boxes:** small black box with the number above the bubble's top-left corner. Editor overlay only, never in snapshots, copies or exports. A toggle shows or hides all. Constant on-screen size at any zoom.
- **No margins:** line breaks are controlled by `\N`; `\pos` overrides margins.
- **Linked move (setting):** moving a bubble moves its text by the same offset, and sending either of
  them to another page with the page box takes the whole group there, since a bubble and its text
  belong on one page.
- **Renumber:** command and button; renumbers bubbles and their text lines together, in the order they sit in the file, so 1, 3, 2, 4 comes out 1, 2, 3, 4. Every bubble line starts a number of its own, so a file holding two bubbles of one number comes out with one each, and a text line goes with the bubble it belongs to even where it sits before it. Numbers never change automatically; deleting leaves gaps.
- **Copying a bubble:** duplicating or pasting one gives the copy the next free number as it is made, and the text line copied with it follows, so a copy is a bubble of its own rather than a second line of the one it came from. A text line copied without its bubble keeps its number and stays with that bubble.
- **Wrapping:** new projects use `WrapStyle: 0`. Lines may carry `\q`, which fit respects.

### What is built so far

- The nine shapes live in `src/suble/shapes.{h,cpp}`, each an ASS drawing in a 100 x 100 box with the
  rectangle its text may use. A bubble is that drawing scaled by `\fscx` and `\fscy`, so with the box
  100 units wide those tags are the bubble's width and height in page pixels and the Scale tool resizes
  it. The outline is written so a new bubble's border comes out about three pixels whatever its size.
  A shape also says how much room a new one of it gets beside a new rectangle, which is 1 x 1: the
  rectangle turned a quarter turn (its own corners rotated about the middle of the box, so a saved
  bubble still reads back as the one it is) comes out as tall as the plain one is wide, and the pair of
  boxes joined at a corner holds a text line in each box, as that panel does, and stands the same way
  up as the panel the owner sent: two turned rectangles
  one above the other, the upper one stepped four tenths of a box to the right, overlapping three
  tenths down, which makes the pair 1.4 turned boxes across and 1.7 down. Its text crosses the pair, so
  its text area is the column both boxes cover.
- Positions are in the script's own coordinates, not page pixels: the renderer keeps the script's
  PlayResX (384 when it has none) and fits it to the page, so a page pixel is `PlayResX / page width`
  script units. `ScriptPage` and `ScriptUnitsPerPixel` in `bubble_lines.h` do the conversion, which is
  what a click on the screen, the number boxes and the hit test all go through.
- `suble::AddBubble` and `suble::AddTextForBubble` (`src/suble/bubble_lines.cpp`) add the lines, each as one
  undo step. A bubble goes after the last line of its page; its text line right after it, one layer up,
  centred in the shape's text area. Asking a bubble that already has a text line picks that line.
- The screen's right-click menu holds Add bubble (shape submenu) and Add text for bubble, and a
  double-click in Standard mode does the same: on empty space a bubble of the picked shape lands there,
  on a bubble its text line. From the button alone a bubble goes in the middle of the page. Under the
  screen comes the page bar and then the row of controls, as Aegisub has its video bar and controls:
  Add bubble with the shape picker, Numbers, Linked move and Renumber, with the zoom at the right end
  of the row where Aegisub's `video_box` keeps it. That row wraps onto a
  second line when the screen is too narrow for it. The wheel over the zoom drop-down steps it by one
  12.5% value from whatever the zoom really is, even when that is not one of the listed values, and it
  steps the way Aegisub turns a wheel into a zoom (`video_display.cpp` OnMouseWheel, SCALE_VIDEO: the
  zoom follows the wheel, so up is larger), which is the direction the wheel has over the screen too.
- The number boxes are drawn by the screen widget over the pages, the same size at any zoom. They are
  never drawn into `RenderPage`, so snapshots, copies and exports do not carry them.
- Still to come with the visual tools: dragging a bubble, and with it the linked move the setting
  already keeps.

## 10. Fit text to bubble

- Two buttons: selected text line, and whole project (one undo step each).
- Changes the font size and inserts `\N` only where a line is too wide. User-typed breaks are kept.
- Text without spaces (Japanese, Chinese) wraps between characters using ICU line-break rules.
- Each shape stores an inscribed rectangle as the usable text area, one for each box it is made of: a
  bubble of a shape with two boxes holds a text line in each, "Add text" fills the next empty one, and
  each line is fitted to its own box.
- A minimum font size applies; if text cannot fit, the line is left unchanged and warned.
- Measurement follows inline tags: `\fn`, `\fs`, `\fscx`, `\fscy`, `\fsp`, `\b`, `\i`, `\r`, `\bord`, `\xbord`, `\ybord` and style defaults. Several `\fs` values in a line are scaled by the same ratio.
- Drawings in text lines are measured by true bounding box (including bezier extents) using `\p` scale, `\fscx`, `\fscy`, `\pbo`; a drawing is an unbreakable item.
- When fitting shrinks a line, drawings are scaled by the same ratio via `\fscx`/`\fscy`: existing values are multiplied, equal pairs rewritten in place, tags stay in the drawing's own block.
- A first version could be an automation macro to test measurement (*verify* that a text measuring function exists in the Lua API).

### What is built so far

- Measuring is done by libass itself (`src/suble/text_measure.{h,cpp}`), the renderer that draws the
  page, so every tag it understands counts and nothing has to be modelled twice. One line is put on a
  measuring canvas of its own and the box its ink covers is read back, in script units. libass's
  rasterizer leaves a few pixels of room around any outline, always the same number, so a rectangle of
  a known size is measured once at the start and that much is taken off again: a 200-unit drawing then
  measures 200 units to within half a unit. A measurement costs about 0.03 ms.
- Tags that would move the line, hide it or cut it off (`\pos`, `\an`, `\clip`, `\fad`, `\alpha` and the
  rest) are dropped before measuring; `\bord` and `\blur` are kept, since that ink is on the page too.
- `suble::FitTextToArea` (`src/suble/fit_text.{h,cpp}`) cuts the text into tokens that add back up to
  the line character for character, so a line that needs no change comes back untouched. Breaks go at
  ICU's line-break opportunities (the root locale, so the text's own script decides and Japanese breaks
  between characters), never next to a `\h` or `\n`, and the user's own `\N` stays where it is.
- Fitting lays the text out greedily at the size it has and, when that does not fit, looks for a
  smaller one in half-unit steps down to the minimum (8 units), each step laid out anew and the
  smallest shrink that fits chosen by a binary search. A line with room to spare grows again the same
  way, up to the size its style gives it and no further, so deleting a word gives back the size an
  earlier fit took away while a short line never swells to fill its bubble. `\fs` values are all multiplied by the same
  ratio, the scaled size is put at the end of the block the line already starts with, and a `\r` gets
  the scaled size of the style it resets to put after it. A drawing is one unbreakable token and takes
  the ratio through `\fscx` and `\fscy` in its own block, which are multiplied when they are there and
  added when they are not; the scale in force before it is put back after the drawing ends.
- `suble::FitTextLines` fits a list of rows into their own bubbles' text areas as one undo step and
  names the rows it could not fit. The Fit and Fit all buttons in the bubble row (and "Fit text to
  bubble" in the screen's right-click menu) call it for the selected text lines or for every text line
  of the project; the status bar says how many lines changed, or which line does not fit its bubble
  above the minimum font size. A whole project costs about 3.5 ms a line.
- The minimum font size is the General page's "Minimum font size for fit text" (`fit/min_size`,
  default 8), so the warning follows whatever the person sets there.
- Not built yet: the warning dialog of section 11; the status bar carries the warning for now.

## 11. Warnings

No timecodes exist, so animated tags have no meaning.

- **Animated tags:** `\fad`, `\fade`, `\move`, `\t` (including on clips and rotations); karaoke tags `\k \K \kf \ko \kt` are listed too.
- **Save warning:** on save, export and after fitting, a dialog lists every affected line by grid line number, with page and tags found, and a Go to line action. Buttons: Save anyway, Cancel, Remove these tags. No "don't show again".
- **Remove these tags** (one undo step): `\move` becomes `\pos` at the start point; `\fad`, `\fade` and whole `\t(...)` blocks removed; karaoke tags removed.
- **Grid warning mark:** one symbol per line, tooltip lists reasons: animated or karaoke tags, failed fit, bubble without text line, text line without bubble, duplicate serial number.
- libass shows animated tags as one frozen state; known limit of the page-slot design.

### What is built so far

- `suble::CheckLines` (`src/suble/warnings.{h,cpp}`) goes through the lines and reports what is wrong
  with each: animated tags (`\fad`, `\fade`, `\move`, `\t`), karaoke tags (`\k`, `\K`, `\kf`, `\ko`,
  `\kt`), text that does not fit its bubble, a bubble with no text line, a text line with no bubble,
  and two lines carrying the same number. A commented line is not drawn, so it is not warned about.
- Whether the text fits is measured, not remembered: `suble::FitCheck` puts each text line through the
  same libass measurement the fitting uses and compares it with its own bubble's text area, so a line
  that spills out says so whether or not anyone has pressed Fit, and stops saying it as soon as the
  text or the bubble is changed to fit. It remembers what it has measured, keyed by the text and the
  area, so a project is measured once and then only where it changes; a change to the styles, which
  is what the sizes are measured against, starts it over.
- `suble::RemoveAnimatedTags` takes those tags off as one undo step: `\move` becomes a `\pos` where the
  movement began, `\fad`, `\fade` and whole `\t(...)` go, the karaoke tags go, and a block left with
  nothing in it goes with them. Every other tag is kept exactly as the person wrote it.
- The grid puts a warning mark beside the line number, in room it keeps at the left of that cell
  whether the line is warned about or not, so a warning appearing never shifts the number; what it
  costs is every number sitting that much further right. The reasons are the cell's tooltip.
- The Warnings dialog lists every warned line by grid line number, with its page and what is wrong
  with it; Go to line (or a double-click) selects it in the grid and scrolls the screen to its page.
  It opens before a save and before an export, where its first button is Save anyway or Export anyway
  and Cancel stops the save, and after a fit, where there is nothing to carry on with and the button
  says Close. "Remove these tags" is there whenever a listed line has any, and takes them off the
  listed lines before carrying on. There is no "don't show again", as section 11 asks.
- What opens it is a line with animated or karaoke tags; what it then lists is everything that is
  wrong, the owner's choice. So a project with a bubble whose text line is still to come, or a line
  that would not fit, is marked in the grid and said in the status bar but does not stop a save.
- Automatic saves never open it: it is on the Save and Save as commands and on Export, not on the
  autosave or on "save on every change".
- Not built yet: nothing of section 11 is outstanding.

## 12. Export and TXT

- File > Export Subtitles... opens the Export dialog as in Aegisub: Filters list with checkboxes (Move Up, Move Down, Select All, Select None), description box, Text encoding dropdown. Kept filters: Clean Tags ("Clean subtitle lines by re-arranging ASS tags and override blocks within the lines") and Fix Styles ("Fixes styles by replacing any style that isn't available on file with Default."). Removed: Karaoke template, Transform Framerate. No TXT filter; TXT is an output format (below).
- **Decision:** Export as TXT is a `SubtitleFormat` (`.txt`), not a filter. In Aegisub, filters only transform the ASS file and the output format is chosen by file extension through `SubtitleFormat`, so a TXT writer fits there. The Export dialog offers it as a format option (for example an Output format dropdown with ASS and TXT); when TXT is chosen, the filters that only make sense for ASS output (Clean Tags, Fix Styles) are skipped and the Text encoding dropdown still applies.
- TXT content: only text lines (layer 1 with a serial number), ordered by serial number, one empty line between them; plain subtitle lines not exported.
- Override tags removed; `\N` and `\n` become a space, so one bubble's text is one line; commented lines skipped.
- Encoding: all Aegisub encodings, with `Unicode (UTF-8)` as the default. Checked in the code (`TextFileWriter`): Aegisub already writes a UTF-8 byte-order mark for every output, so `Unicode (UTF-8)` is already UTF-8 with BOM and no extra "with BOM" entry is needed (it would duplicate the default). If a UTF-8 file without BOM is wanted, that would be the new entry, for example `Unicode (UTF-8, no BOM)`; not added yet. The choice is saved in settings and applies to ASS and TXT output. Line-ending choice is a possible addition.
- Purpose: raw text in order for use in a standard image editor.

## 13. Preferences

All Aegisub preferences kept except audio-related ones.

Page order as in Aegisub, without the audio pages: General, Screen (was Video), Interface, Backup, and later Interface > Colours, Interface > Hotkeys, Automation and Advanced.

General page: Show main toolbar; Automatically load linked files (Never / Always / Ask — for Suble the linked page images of a project, and the default is Always, not Aegisub's Ask, because the pages are the content); Undo Levels; Recently Used Lists > Files. Not kept: Check for updates on startup (Suble has no updater); Save UI state in subtitles files (Suble saves `.suble` projects, which carry the editor's state in the project itself, and its only ASS output is Export, which — like Aegisub's own AssExporter — writes a copy of the script, and `AssFile`'s copy constructor does not carry ProjectProperties, so no exported script has an `[Aegisub Project Garbage]` section to gate). Toolbar Icon Size, which the main toolbar takes up as soon as it changes, as Aegisub's toolbars do; the Find/Replace limit waits for Find/Replace; the Default styles sub-page waits for new files to take a style catalog.

Interface page: Enable call tips (Aegisub's `App/Call Tips`, the arguments of the tag under the caret, off by default as in Aegisub), the screen scroll speed and the Hide overrides symbol (both Suble's), Shift+Enter adds \n, and Dictionaries path (Aegisub's `Path/Dictionary`, default `?user/dictionaries`: where downloaded dictionaries and the person's own word list go, while the ones that ship stay in `?data/dictionaries` and are read as well). Aegisub's Character Counter group is not kept: Suble has no character counter, and its two thresholds count characters per second.

Appearance (Suble's own, on the Interface page): the window itself is dark or light, dark by default. Aegisub follows the system and has no such option, but Suble's editor colours come as themes that assume one or the other.

Colors page (Aegisub's Interface > Colors): a Color Theme drop-down above the groups. "Factory" is Aegisub's own set, built in; the rest are the theme files in `?data/themes` and `?user/themes`, taken from sgt0/aegisub-themes and shipped as GPL-3 data with their licence and credit beside them (see `themes/README.md`). Dracula is the one a new install starts with, to match the dark window. Picking a theme drops the colours set by hand, and the button under the groups puts them back to the theme's own. Then the Syntax Highlighting group as Aegisub has it, except the karaoke template and variable colours (karaoke templating is an Automation feature), and the Subtitle Grid group with "Current page background" in place of Aegisub's "In frame background", plus "Highlight the lines of the page on the screen" (Aegisub's `Subtitle/Grid/Highlight Subtitles in Frame`) and a button that puts every colour back to Aegisub's. Not kept: the Audio Display and Audio Color Schemes groups (no audio), Collision and CPS Error (no timing), and the Visual Typesetting Tools groups until the visual tools draw something. The page credits him above the drop-down, with a button to his site (https://github.com/sgt0/aegisub-themes).

Grid: Aegisub's columns without the ones that need timings - #, Layer, Style, Actor, Effect, Left, Right, Vert, Text - each as wide as what is in it, a column nobody has filled left out, the text column taking the rest, and a right-click menu on the header for the ones that may be hidden, as in Aegisub. The rows are one line of text high. The line number column is wider than its content, for the warnings of phase 4.

Backup page: Automatic Save (Enable, Interval in seconds, Path, Autosave after every change — which saves the project itself, as Aegisub's does, not a copy) and Automatic Backup (Enable, Path: a copy of the project as it was, named `<name>.ORIGINAL.suble`, written when it opens).

Screen page (was Video): Show pages in slider (was Show keyframes in slider); Only show visual tools when mouse is over screen; Scrolling / Ctrl+Scrolling / Shift+Scrolling on the screen (resize box, reversed, zoom, reversed, pan, X/Y swapped, nothing); Default Zoom; Screen width / Screen height (with reset buttons); "Aligning the widest image to the screen automatically" (Suble option, default on: zooms out so the widest image fits the screen width and keeps that when the screen size changes; a manual Ctrl+wheel zoom pauses it until Reset Screen Pan); Screenshot save path.

Removed: Seek video to line start on selection change, Automatically open audio when opening video, Fast jump step in frames, the Script Resolution section, the Layout Resolution section (the renderer drops LayoutResX/LayoutResY, so the options could not change anything; the two fields stay in Script > Properties) and the YCbCr Matrix section (every option there describes a video's colour space, which page images do not carry; the script's own matrix stays in Script > Properties).

Advanced: Video entry renamed Text Rendering; Subtitles provider renamed Text provider (read-only if libass is the only one); Video provider and FFmpegSource entries removed.

## 14. Compatibility requirements

- ASS files written by the app open in Aegisub and other ASS tools; bubbles and text are ordinary lines.
- libass is the only renderer.
- Aegisub Lua scripts and macros run unchanged where they do not depend on time or video.
- Unknown header sections and extradata are preserved.

### Automation

Automation 4 Lua as Aegisub has it, through a small host of Suble's own (`src/suble_qt/automation.cpp`,
the lean host of `docs/suble/spike-headless`) that follows Aegisub's `LuaScript`, `LuaCommand`,
`LuaThreadedCall`, `LuaProgressSink`, `AutoloadScriptManager` and `LocalScriptManager` line by line.
The subtitles object scripts change (`LuaAssFile`) and the `aegisub.*` functions are Aegisub's own
files, shared with it through `auto4_host.h`, so a script sees exactly what it sees in Aegisub.

- **Scripts**: `.lua` and `.moon` files, loaded from the autoload folders when Suble starts (Aegisub's
  "Path/Automation/Autoload", `?user/automation/autoload/|?data/automation/autoload/`, several at once as
  Aegisub loads them), with Aegisub's include folders ("Path/Automation/Include") and its `?cache/auto4cache`
  for compiled MoonScript. The ones a file names in its "Automation Scripts" are loaded when it is opened,
  after Aegisub's question whether to trust their authors; `~` is the file's own folder and `$` the
  "Path/Automation/Base" folder, which Suble decodes (Aegisub uses that option undecoded there, so a `$`
  script is never found). A new file has none.
- **Automation menu**: Automation Manager, a separator, then every macro, sorted, a `/` in a macro's name
  making a submenu, or "No Automation macros loaded" (Aegisub's `AutomationMenu`). As the menu opens,
  each macro's validation function decides whether its entry can be used and gives the help shown in
  the status bar, and a macro with an is-active function is a check entry, ticked while it is active.
- **Running a macro**: on a background thread behind Aegisub's progress window (a raised panel with no
  caption: the title, a bar, the task, Cancel, and below them what the script writes out with
  `aegisub.debug.out` up to "Automation/Trace Level", 3). A run that wrote something, or failed, leaves the
  window open with a Close button so it can be read. Its changes are one undo step named after the
  macro, or one per undo point the script set; the lines it returns become the selection. A run that
  fails or is cancelled changes nothing. Aegisub's Windows taskbar progress is left out.
- **Automation Manager**: Aegisub's list (L for the file's own scripts, G for the autoload ones; red for
  a script that failed to load, yellow for one with warnings) with Add, Remove, Reload, Show Info and
  Rescan Autoload Dir; modeless, as Aegisub's. Adding and removing changes the file's "Automation Scripts".
- **Messages**: errors and warnings that Aegisub gives with `wxLogError` and `wxLogWarning` (a script that
  failed to load, a macro's validation error) are shown together in one message box, and go to the log.
- **What a script can reach**: `text_extents` measures as Aegisub does (GDI on Windows, the toolkit's own
  text measuring elsewhere, which there is Qt's); `aegisub.dialog.open` and `.save` are Qt's file dialogs;
  the clipboard, `decode_path` (with `?script` for the file's folder), `file_name`, `gettext`,
  `project_properties` and `set_status_text` work as in Aegisub. As in Aegisub with no video or audio
  open, `frame_from_ms`, `ms_from_frame`, `video_size`, `keyframes` and `get_audio_selection` give nothing
  (risks 5 and 6 below).
- **Bundled**: Aegisub's include files, and of its autoload scripts the ones that suit pages: Clean Tags,
  Strip tags, Add edgeblur and Make fullwidth. Kara-templater, karaoke auto-leadin and select overlaps
  are about karaoke and timing, which Suble does not have, and are left out.
- *Later*: script dialogs (`aegisub.dialog.display`); export filters in File > Export, which are already
  registered and listed; the Automation page of the options; hotkeys for macros.

### Packages

Suble is packaged as Aegisub is, on each system, from `packages/suble`; the icon every package uses is
in `packages/suble/icons`. Suble's pictures are drawn as three SVG masters in `packages/suble/art`: the
icon, the installer's side panel and the About box's picture (420x240, at the top of the About box as
Aegisub's splash is). `packages/suble/art/render.py` makes every file from them: the icon's `.ico`,
`.icns` and Linux sizes, the installer's bitmaps at Aegisub's two sizes each (the side panel, and the
icon as its corner logo), and the About picture at 1x and 2x.

- **suble.exe** carries its icon, version information (from `git_version.h`, as Aegisub's: a tag such
  as `v0.1.0` is the version, an untagged build the revision, branch and hash) and manifest, as
  Aegisub's `src/res` gives `aegisub.exe`, and the names the shell shows for its file type.
- **Windows portable zip**, `meson compile suble-win-portable`: the program, `NOTICES.txt`, the
  translations, dictionaries and themes, Qt by `windeployqt`, and the `config.ini` that makes it
  portable, zipped as `Suble-<version>-<arch>-portable.zip`, as Aegisub's `create-portable.ps1`.
- **Windows installer**, `meson compile suble-win-installer`: Inno Setup, from Aegisub's
  `aegisub3.iss` and its fragments, installing the same staged files without `config.ini`, so an
  installed copy keeps its settings in `%APPDATA%\Suble`. It registers `.suble` as Aegisub registers its
  own types, opening in Suble only when nothing else opens it already, and runs the VC++ runtime.
  Automation is installed as Aegisub's `fragment_automation.iss` installs it: the include files with the
  program, read-only, and the bundled macros as the "Automation Scripts > Bundled macros" component.
  Left out from Aegisub's: the karaoke and timing macros, the demos and DependencyControl, codecs, the
  update checker, `installer_config.json` and the migration from old Aegisub installations.
- **Automation files**: every package carries Aegisub's `automation/include` and the bundled autoload
  scripts in `automation/` beside the other data (`?data/automation`), as Aegisub's packages do.
- **Linux**, `meson install --tags suble`: the program into `bin`, its data into `share/suble`
  (Aegisub's `P_DATA`), a desktop entry, metainfo, hicolor icons and a MIME type for `.suble`, under the
  ID `io.github.takcsik24.Suble`. An installed copy takes its dictionaries from `/usr/share/hunspell`, as
  Aegisub does there. It looks for its data in `share/suble` beside its `bin` folder first, as on macOS
  it looks in the bundle, then where it was built to be; for an ordinary install those are the same folder.
- **Linux downloads**, from CI's `linux-packages` job: a source tarball, as Aegisub's CI makes it
  (`meson dist --include-subprojects`, repacked as `Suble-<version>.tar.xz`), and, as Suble is in no
  distribution yet, an AppImage made from that install with linuxdeploy and its Qt plugin. The AppImage
  is built on Ubuntu 24.04 with Ubuntu's Qt and carries Qt (its X11 plugin, which Wayland desktops run
  through XWayland), libass and the other libraries, so it runs on distributions with glibc 2.39 or
  newer. Being a single file, it does not add a menu entry or claim `.suble` files by itself.
- **macOS**, `meson compile suble-osx-bundle` then `suble-osx-dmg`: `Suble.app` with its data in
  `Contents/SharedSupport` (Aegisub's `?data` there), Qt by `macdeployqt` and the Homebrew libraries
  it leaves out (loaded through `@rpath`) copied after it, the build failing if anything in the bundle
  still points into `/opt` or `/usr/local`, `.suble` as its document
  type, signed ad hoc unless `SUBLE_BUNDLE_SIGNATURE` names an identity; on a disk image beside a link to
  Applications, without the hand-made window layout Aegisub has for `Aegisub.app`.
- Only `.suble` is associated with Suble on every system.
- Suble opens the files it is started with, as Aegisub's `Project::LoadList`: the first project or ASS
  script, and the images as pages where Aegisub takes a video. On macOS the files the Finder opens come
  the same way.
- CI makes every package. It installs the Windows installer silently, checks the files and the
  association, starts the installed copy and uninstalls it; it installs Linux into a scratch folder and
  validates the desktop files; it starts `Suble.app` and checks its data is in the bundle.

### Licences in a built Suble

- `packages/suble/NOTICES.txt` holds the licence texts that travel with a Windows build: Suble and
  Aegisub's own (the 3-clause BSD `LICENCE`), each library the build links (Qt, libass, HarfBuzz,
  FriBidi, GNU libiconv, FreeType, ICU, Hunspell with MySpell's notice, LuaJIT with Lua's notice, and
  LPeg, which Aegisub's Lua support carries), and the third-party code Qt
  carries in the parts of it Suble ships (Qt Core, GUI, Widgets and Network on Windows x64, as qtbase's
  `qt_attribution.json` files give them). `tools/make-notices.py` builds it, pinned to the versions
  the build uses; run it again after updating a wrap or the Qt version.
- It goes in the main folder, beside `suble.exe`, in the portable zip and in the installer alike, as
  Aegisub's installer puts its `license.txt` beside `aegisub.exe`.
- FriBidi and libiconv (LGPL) are linked statically, which the LGPL allows when the program's source
  is to be had so they can be replaced; the About and the README say where Suble's source is, and the
  notices say how to rebuild with a changed copy.
- The About keeps Aegisub's credits list, with Hunspell when the spell checker is built in, as
  Aegisub's has it under `WITH_HUNSPELL`.

## 15. Risks and items to verify

1. Refactoring needed to separate the ASS model and automation host from wxWidgets (see aegisub-review.md).
2. libass handling of `\an7` drawings not starting at the origin, outline thickness under scaling, `LayoutRes` use. *Resolved by the render spike:* drawings keep their offset from `\pos`, so shapes must be normalised to start at 0,0; `LayoutRes` has no effect; borders scale with the page when `ScaledBorderAndShadow: yes`.
3. Wrapping width of positioned `\an5` lines under `WrapStyle: 0`. *Resolved:* `\pos` does not narrow the wrap width, per-line margins do, and Suble does not wrap by margins (section 9: breaks are `\N`), so uneven margins never arise. What is left is libass's own smart wrap of a line wider than the page less the style's margins, and the owner's test (a long line in a near page-wide bubble) shows it wrapping inside the bubble as intended, with Fit writing the same breaks as `\N`. The "does not fit" warning measures the line as written, without that wrap, so it flags such a line until Fit makes the breaks explicit; kept as it is.
4. Performance and memory of very tall strips with blur and clip. *Resolved:* rendering is not the problem (about 6 ms for a 800 x 20000 strip), and the owner finds very tall images fine on the Qt side too.
5. Scripts that read or write times on a page-slot timeline. *To test once Automation is in.* If scripts that need real timecodes misbehave on page slots, Suble may warn when such a script is run; to be decided on what the test shows.
6. Scripts that assume a single `PlayRes` when pages differ. *To test once Automation is in.*
7. Whether target users' scripts use the Effect field. *Resolved:* only `bubble N` and `text N` mean anything to Suble; any other Effect text is left alone and ignored, and the owner expects those two to be rare outside Suble. libass gives no meaning to them either: it acts only on an Effect starting exactly with `Banner;`, `Scroll up;` or `Scroll down;` and passes anything else with a debug message (`ass_parse.c` `ass_apply_transition_effects`). Karaoke templates do not matter to Suble, which keeps no timings; Aegisub's Apply karaoke template is offered only when a line's Effect starts with `template` (`kara-templater.lua` `macro_can_template`), and karaoke tags are warned about. Automation scripts that rewrite Effect belong to editing, which comes after the translating and checking the bubbles serve; editors mask the original text and drop the bubble lines and their numbers anyway.
8. Licences of reused code, Qt PDF and added libraries. *Resolved:* section 14's licences note covers the Windows build, and Suble does not use Qt PDF. Aegisub's icons are part of the Aegisub project and under its `LICENCE`; the perspective tool's icons come from arch1t3cht's fork, which uses Aegisub's licence and is meant to go upstream. `subprojects/iconv`, as Aegisub vendors it, had `COPYING` (the GPL, for libiconv's program) but not the `COPYING.LIB` its README names for the library, which upstream Aegisub lacks too; Suble adds it, the GNU Library General Public License version 2 that libiconv 1.13's headers name, as libiconv ships it, and `NOTICES.txt` takes the library's text from it. LuaJIT (with Lua's notice) and LPeg are in the notices now that Automation links them; the bundled scripts carry their own licences in the files (Clean Tags' MIT notice) or are Aegisub's.

## 16. Phases

1. Spikes: tall strip rendering speed; image sequence with different page sizes; four or five well-known Lua scripts against a page-slot script; `\an7`/`\an5` behaviour; headless core extraction.
2. Core without UI: project file, ASS round trip, page layout, TXT export.
3. Minimal Qt shell: pages panel, screen with libass overlay, grid, edit box.
4. Bubbles and fit text: shapes, numbering, number boxes, fit, warnings.
5. Visual tools: section 7.
6. Remaining features: automation manager, styles manager, fonts collector, assistants, spell checker, preferences, packaging, tests on three systems.
