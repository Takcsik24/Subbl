// Subbl core: style operations of the Styles Manager and Style Editor (wx-free), after Aegisub's
// dialog_style_editor.cpp / dialog_style_manager.cpp.
#pragma once

#include <string>
#include <vector>

class AssFile;
class AssStyle;

namespace subbl {

class Document;

/// True when a line uses style `name` (exactly) or has a \r tag naming it.
bool StyleIsUsed(Document const& doc, std::string const& name);
/// Replace every use of `from` by `to`: line styles and \r tags (Aegisub StyleRenamer).
void ReplaceStyleUsage(Document &doc, std::string const& from, std::string const& to);

enum class StyleApply { Ok, NameConflict };

/// The Style Editor's Apply on the current script: `original` is the style's current name, empty for a new style.
/// The name must be unique (case-insensitive) among the other styles. A changed name of an existing style can
/// also rename its uses (`rename_usage`). One undo step, "style change".
StyleApply ApplyStyle(Document &doc, std::string const& original, AssStyle const& edited, bool rename_usage);

/// Put a copy of `style` into the script: replaces the style with the same name (case-insensitive), else appends.
/// Does not commit; the caller commits once for a batch.
void PutStyle(AssFile &ass, AssStyle const& style);
/// Delete the styles with these names and commit "style delete".
void DeleteStyles(Document &doc, std::vector<std::string> const& names);
/// Put the styles in this order (names of all styles) and commit "style move".
void ReorderStyles(Document &doc, std::vector<std::string> const& order);
/// The styles of a .subbl project or an ASS script file's bytes. Empty with `error` set when it cannot be read.
std::vector<AssStyle> StylesOfFile(std::string const& bytes, bool project, std::string &error);

}
