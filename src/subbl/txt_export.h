// Subbl core: plain-text export of bubble text (wx-free)
#pragma once

#include <string>
#include <vector>

class AssFile;

namespace subbl {

/// The entries of the TXT output, in output order: one string per exported text line, with tags
/// removed and line breaks turned into spaces. See ExportText for the selection rules.
std::vector<std::string> ExportTextEntries(AssFile const& ass);

/// Text for the TXT output format: only non-comment lines on layer 1 whose Effect is "text N",
/// ordered by N (stable for equal numbers), override tags removed, line breaks (\N, \n) turned
/// into a single space so one bubble's text is one line, one empty line between entries.
/// Plain subtitle lines are not exported. Returns UTF-8 without a BOM; the caller applies the
/// chosen text encoding.
std::string ExportText(AssFile const& ass);

}
