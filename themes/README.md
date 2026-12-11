# Colour themes

The colour sets in this folder come from **[sgt0/aegisub-themes](https://github.com/sgt0/aegisub-themes)**
(© sgt0), generated from that project's palettes and rewritten under Subbl's own option names. They are
covered by the **GNU General Public License v3.0** in `LICENSE.txt`, not by Subbl's own licence, and they
are data read at run time: no part of them is compiled into the program.

Each file holds one theme:

```json
{ "name": "Dracula", "colours": { "Subtitle/Syntax/Tags": "#5a5a5a", ... } }
```

The names are the ones the Colors page uses (Aegisub's `Colour/...` options without the prefix). A colour
a theme leaves out falls back to the Factory set, which is Aegisub's own and lives in the program.

Subbl reads `?data/themes` and `?user/themes`, so a theme of your own goes in the second one and needs no
rebuild. The palettes the themes are drawn from (Ayu, Catppuccin, Dracula, Solarized, Zenburn and the
rest) belong to their own projects, under their own licences.
