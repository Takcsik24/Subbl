// Suble core: bubble serial numbers (wx-free)
#pragma once

#include <optional>
#include <string>
#include <vector>

class AssDialogue;
class AssFile;

namespace suble {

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
/// line's number with it. Every bubble line starts a number of its own, so a file where a bubble was
/// copied and both carry the same number comes out with one each. Returns the number of distinct
/// bubbles after renumbering.
int Renumber(AssFile &ass);

/// The rows given, plus every other line carrying the same number as one of them: a bubble and its
/// text lines move together. Sorted, with no row twice.
std::vector<int> GroupRows(AssFile const &ass, std::vector<int> const &rows);

/// Give lines just added to the file numbers of their own: every bubble among them takes the next
/// free number and the text lines added with it follow, so a copied bubble is a new bubble rather
/// than a second line of the one it came from. Text lines added without their bubble keep the number
/// they have, so they stay with the bubble they belong to.
void RenumberAdded(AssFile &ass, std::vector<AssDialogue *> const &added);

}
