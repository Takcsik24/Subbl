// Reading a script in a charset the person picks (Aegisub's "Open Subtitles with Charset").
#pragma once
#include <string>
#include <vector>

namespace subbl {

/// The encodings this build can read, with Aegisub's names ("Local", "Unicode (UTF-8)", ...).
std::vector<std::string> Encodings();

/// Convert the bytes from `encoding` to UTF-8. False with `error` set when it cannot be done.
bool ToUtf8(std::string const& bytes, std::string const& encoding, std::string &out, std::string &error);

}
