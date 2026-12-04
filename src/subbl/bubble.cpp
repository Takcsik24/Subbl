#include "bubble.h"

#include "ass_dialogue.h"
#include "ass_file.h"

#include <algorithm>
#include <charconv>
#include <map>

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
	// Distinct old numbers, ascending, mapped to 1..N
	std::map<int, int> mapping;
	for (auto const& line : ass.Events)
		if (auto serial = ParseSerial(line.Effect.get()))
			mapping.emplace(serial->number, 0);
	int next = 0;
	for (auto& entry : mapping) entry.second = ++next;

	for (auto& line : ass.Events) {
		if (auto serial = ParseSerial(line.Effect.get()))
			line.Effect = FormatSerial({serial->kind, mapping[serial->number]});
	}
	return next;
}

}
