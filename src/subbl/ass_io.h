// Subbl core: reading and writing ASS scripts without losing data Aegisub's own reader drops (wx-free)
//
// Aegisub's AssParser drops: comment lines in [Script Info], unknown sections, and the Collisions
// header. Subbl keeps the first two so a script written by another tool round-trips unchanged.
// Collisions is still removed on purpose (nothing supports it and bad values crash VSFilter).
// Unknown keys inside [Aegisub Project Garbage] are not kept (same as Aegisub).
// The position of unknown sections is not kept: they are written after the known sections.
#pragma once

#include <string>
#include <vector>

class AssFile;

namespace subbl {

struct RawSection {
	std::string header;               ///< for example "[Custom Data]"
	std::vector<std::string> lines;   ///< verbatim, without line endings
};

struct Preserved {
	std::vector<std::string> info_comments;   ///< ';' lines of [Script Info], in order
	std::vector<RawSection> unknown_sections;
	std::string line_ending = "\n";           ///< "\n" or "\r\n", taken from the input
};

/// Parse ASS text (UTF-8, optional BOM) into `ass` and collect what the parser would drop.
/// Returns false and sets `error` if the script cannot be read (for example an unknown ScriptType).
bool ParseScript(std::string const& text, AssFile &ass, Preserved &keep, std::string &error);

/// Write the script. Order: [Script Info], [Aegisub Project Garbage] (only if it has data), styles,
/// fonts/graphics, events, [Aegisub Extradata], then the preserved unknown sections.
/// Writing what ParseScript returned and parsing it again gives the same script.
/// `ui_state` false leaves out the four keys Aegisub's "App/Save UI State" gates: the zoom, the scroll
/// position, the active line and the video position.
std::string WriteScript(AssFile const& ass, Preserved const& keep, bool ui_state = true);

}
