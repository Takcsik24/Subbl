# Render spike results (phase 3.0, 4 December 2026)

Program: `tests/subbl/render_spike.cpp` (meson target `subbl-render-spike`), run in CI (Ubuntu, libass 0.17.4, DejaVu and Lato fonts present). It calls libass directly and measures the tight box of the rendered pixels. Boxes include a 1 px antialiasing fringe per side (a 200 x 100 rectangle measures about 202 x 102).

## Findings and what they mean for Subbl

1. **Do not render pages with different sizes against one PlayRes.** A page 800 x 3000 with a script of PlayRes 800 x 1200 is stretched 2.5 times vertically (the 200 x 100 rectangle became 202 x 252).
   - **Fix, verified:** for each render, use a copy of the script header with `PlayResX` unchanged and `PlayResY = round(PlayResX * page_height / page_width)`, and give libass the page's real size as frame size. The rectangle then lands at its script coordinates 1:1 (page 800 x 3000: x=99 y=99, 202 x 102; page 1200 x 2000 with PlayRes 800 x 1333: scale exactly 1.5, no stretch).
   - Alignments (`\an2`, margins) follow the real page edges, because PlayResY follows the page.
   - The stored script keeps one PlayRes for scripts and the editor; only the render copy changes.
2. **`LayoutRes` is not needed.** In libass 0.17.4 it changed nothing in any test. With `ScaledBorderAndShadow: yes`, borders scale exactly with frame size over PlayRes (border 10 gives 11 px per side at 1x and 21 px at 2x, including the fringe). With `no`, borders keep absolute pixels when storage size equals frame size, and scale when storage size is the PlayRes. The Aegisub provider sets storage size equal to the frame size, so scripts with `no` get borders in page pixels. Subbl scripts should use `yes`.
3. **Drawings keep their offset from `\pos`.** A drawing spanning 100..300 by 100..200 with `\an7\pos(50,50)` appears at 150,150 (pos plus the drawing's minimum coordinates), not at 50,50. With `\an5` the drawing is centred by its size and then shifted by its minimum. A drawing that starts at 0,0 is centred exactly on `\pos` with `\an5`.
   - **Rule:** bubble shapes (and anything from the vector tools) must be normalised so their minimum coordinates are 0,0, or the offset compensated when positioning.
4. **Wrapping of positioned text.**
   - `\pos` does not narrow the wrap width; the full page width (minus margins) is used. Text near an edge is pushed back inside the page (a line at `\pos(700,600)` ended at the right edge, x=800).
   - Per-line `MarginL` and `MarginR` do set the wrap width of a `\pos` line: margins of 250 and 250 on an 800 px page gave a column about 265 px wide, centred on the position.
   - `\q2` disables wrapping; explicit `\N` works.
   - **Fit text** can therefore set the margins to the bubble's text width and let libass wrap, or insert `\N`. Still to verify: asymmetric margins for bubbles away from the page centre.
5. **Tall strips are cheap to render.** A strip 800 x 20000 with 300 text lines and 100 drawings, each with blur and clip: 26 ms for the first frame (font setup), then 6 ms per frame; the images are alpha masks of about 22 Mpx in total. A 2000 px chunk takes 1 to 3 ms. Rendering the whole strip is fine and chunking is not needed. The remaining cost is on the Qt side: decoding very tall page images (800 x 20000 x 4 bytes is 64 MB) and drawing only the visible part.

## Raw results

```
A1  frame=800x1200  playres=800x1200  -> x=99 y=99 w=202 h=102
A1b frame=1600x2400 playres=800x1200  -> x=199 y=199 w=402 h=202
A2  frame=800x3000  playres=800x1200  -> x=99 y=249 w=202 h=252   (stretched)
A3  frame=800x3000  playres=800x3000  -> x=99 y=99 w=202 h=102
A4  frame=1200x2000 playres=800x1333  -> x=150 y=150 w=300 h=150
B1  drawing 100..300 x 100..200, \an7\pos(50,50) -> x=149 y=149 w=202 h=102
B2  same, \an5\pos(400,600) -> x=399 y=649 w=202 h=102
B3  normalised 200x100, \an5\pos(400,600) -> x=299 y=549 w=202 h=102
C1  40 words, \an5\pos(400,600) -> x=31 y=445 w=737 h=308
C2  same at \pos(700,600) -> x=331 y=445 w=469 h=308
C3  MarginL=MarginR=250 -> x=267 y=205 w=265 h=788
C4  \q2 -> x=0 y=585 w=798 h=28
C5  explicit \N, 3 lines -> x=230 y=545 w=339 h=108
D0  border 10, 1x                         -> w=222 h=122
D1  border 10, 2x frame                   -> w=442 h=242
D2  2x frame with LayoutRes               -> w=442 h=242
D4  ScaledBorderAndShadow no, 2x frame    -> w=422 h=222
D6  no, 2x frame, storage = PlayRes       -> w=442 h=242
E1  strip 800x20000: first 26 ms, then 6 ms, 6 ms; 800 images, 22.0 Mpx
E2  chunk 800x2000: 3 ms then 1 ms
```
