// Subbl core: plain-text export of bubble text (wx-free)
#pragma once

#include <string>

class AssFile;

namespace subbl {

/// Text for the TXT output format: only non-comment lines on layer 1 whose Effect is "text N",
/// ordered by N (stable for equal numbers), override tags removed, line breaks (\N, \n) turned
/// into a single space so one bubble's text is one line, one empty line between entries.
/// Plain subtitle lines are not exported. Returns UTF-8 without a BOM; the caller applies the
/// chosen text encoding.
std::string ExportText(AssFile const& ass);

}
