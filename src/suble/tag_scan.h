// Suble core: walking the override tags of a line's text without rewriting it (wx-free)
//
// Aegisub's AssDialogue::ParseTags() parses tags into values and writes them all back out again, which
// is what the edit box wants. Fitting and measuring instead keep the user's text exactly as typed and
// only touch the few tags they have to, so they walk it with these two.
#pragma once

#include <string>
#include <string_view>

namespace suble {

/// How far the tag whose name starts at `at` (just past its backslash) reaches, never past `block_end`.
/// A tag with a bracketed parameter list, `\t(...)` and `\clip(...)` among them, ends at its closing
/// bracket; any other ends where the next tag starts.
size_t TagEnd(std::string const& text, size_t at, size_t block_end);

/// Whether the tag whose name starts at `at` is `name`: the name matches and no letter follows it, so
/// `\alphabet` is not `\alpha` and `\fsp` is not `\fs`.
bool TagIs(std::string const& text, size_t at, std::string_view name);

/// The value of the tag at `at` when it is a plain number (`\fs20.5`, `\p1`), else `fallback`.
/// `after` is set past the number when it is given.
double TagNumber(std::string const& text, size_t at, size_t block_end, double fallback, size_t *after = nullptr);

}
