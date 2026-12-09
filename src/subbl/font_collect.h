// Fonts Collector (Aegisub dialog_fonts_collector.cpp): find the fonts a script uses and copy them.
#pragma once
#include <functional>
#include <string>
#include <vector>

#include <libaegisub/fs.h>

class AssFile;

namespace subbl {

enum class FontCollectMode {
	CheckOnly,            ///< only say which fonts are used and whether they are installed
	CopyToFolder,
	CopyToScriptFolder,
	CopyToZip,
	SymlinkToFolder,      ///< not on Windows, as in Aegisub
};

/// text and a colour: 0 plain, 1 good, 2 bad, 3 warning (Aegisub's log colours).
using FontCollectLog = std::function<void(std::string const& text, int colour)>;

struct FontCollectResult {
	std::vector<agi::fs::path> paths;   ///< the font files the script uses
	bool ok = false;                    ///< everything was found and copied
};

/// Collect the fonts of `ass`. `destination` is a folder, or the .zip file for CopyToZip.
FontCollectResult CollectFonts(AssFile const& ass, FontCollectMode mode, agi::fs::path const& destination,
                               FontCollectLog log);

}
