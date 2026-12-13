// Subbl core: bubble serial numbers (wx-free)
#pragma once

#include <optional>
#include <string>

class AssFile;

namespace subbl {

enum class SerialKind { Bubble, Text };

struct Serial {
	SerialKind kind;
	int number;
};

/// Parse an Effect field such as "bubble 12" or "text 12". Anything else gives nullopt.
std::optional<Serial> ParseSerial(std::string const& effect);

/// Format a serial back into an Effect field ("bubble N" / "text N").
std::string FormatSerial(Serial serial);

/// The next free number: highest serial in the file plus one (1 for an empty file).
/// Numbers are never reused automatically, so deleting a bubble leaves a gap.
int NextSerial(AssFile const& ass);

/// Renumber bubbles and their text lines together as 1..N in the order they sit in the file, so the
/// first bubble becomes 1 whatever it was called: 1, 3, 2 comes out 1, 2, 3. A bubble keeps its text
/// line's number with it. Returns the number of distinct bubbles after renumbering.
int Renumber(AssFile &ass);

}
