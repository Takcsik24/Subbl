#include "bubble.h"

#include "ass_dialogue.h"
#include "ass_file.h"

#include <algorithm>
#include <charconv>
#include <map>
#include <set>

namespace subbl {

std::optional<Serial> ParseSerial(std::string const& effect) {
	SerialKind kind;
	std::string_view rest(effect);
	if (rest.substr(0, 7) == "bubble ") { kind = SerialKind::Bubble; rest.remove_prefix(7); }
	else if (rest.substr(0, 5) == "text ") { kind = SerialKind::Text; rest.remove_prefix(5); }
	else return std::nullopt;

	int number = 0;
	auto [end, ec] = std::from_chars(rest.data(), rest.data() + rest.size(), number);
	if (ec != std::errc() || end != rest.data() + rest.size() || number < 1) return std::nullopt;
	return Serial{kind, number};
}

std::string FormatSerial(Serial serial) {
	return (serial.kind == SerialKind::Bubble ? "bubble " : "text ") + std::to_string(serial.number);
}

int NextSerial(AssFile const& ass) {
	int highest = 0;
	for (auto const& line : ass.Events)
		if (auto serial = ParseSerial(line.Effect.get()))
			highest = std::max(highest, serial->number);
	return highest + 1;
}

int Renumber(AssFile &ass) {
	// The order the bubbles are in is the order they are numbered in: the first one in the file
	// becomes 1 whatever it was called before, so a page read top to bottom counts up. Every bubble
	// line starts a number of its own, so two bubbles that carry the same number -- which is what
	// copying one leaves behind -- come out as two. A text line joins the number being worked on,
	// even where it comes before its own bubble.
	struct Group {
		int number = 0;        ///< the new number
		bool has_bubble = false;
	};
	std::map<int, Group> open;   // old number -> the group its lines are going into
	int next = 0;

	for (auto& line : ass.Events) {
		const auto serial = ParseSerial(line.Effect.get());
		if (!serial) continue;
		auto &group = open[serial->number];
		const bool is_bubble = serial->kind == SerialKind::Bubble;
		if (group.number == 0 || (is_bubble && group.has_bubble)) {
			group.number = ++next;
			group.has_bubble = false;
		}
		group.has_bubble = group.has_bubble || is_bubble;
		line.Effect = FormatSerial({serial->kind, group.number});
	}
	return next;
}

std::vector<int> GroupRows(AssFile const &ass, std::vector<int> const &rows) {
	std::set<int> numbers;
	for (int row : rows) {
		int at = 0;
		for (auto const &line : ass.Events) {
			if (at++ != row) continue;
			if (const auto serial = ParseSerial(line.Effect.get())) numbers.insert(serial->number);
			break;
		}
	}
	std::set<int> all(rows.begin(), rows.end());
	int row = 0;
	for (auto const &line : ass.Events) {
		const auto serial = ParseSerial(line.Effect.get());
		if (serial && numbers.count(serial->number)) all.insert(row);
		++row;
	}
	return std::vector<int>(all.begin(), all.end());
}

void RenumberAdded(AssFile &ass, std::vector<AssDialogue *> const &added) {
	// Only the bubbles among the new lines take a new number; a text line added on its own keeps the
	// one it has, or it would be left pointing at a bubble that is not there.
	std::map<int, int> mapping;   // old number -> the number it takes here
	int next = NextSerial(ass);
	for (auto *line : added) {
		const auto serial = line ? ParseSerial(line->Effect.get()) : std::nullopt;
		if (!serial || serial->kind != SerialKind::Bubble) continue;
		if (mapping.find(serial->number) == mapping.end()) mapping.emplace(serial->number, next++);
	}
	if (mapping.empty()) return;
	for (auto *line : added) {
		const auto serial = line ? ParseSerial(line->Effect.get()) : std::nullopt;
		if (!serial) continue;
		const auto found = mapping.find(serial->number);
		if (found != mapping.end()) line->Effect = FormatSerial({serial->kind, found->second});
	}
}

}
