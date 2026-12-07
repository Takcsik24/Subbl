#include "styles.h"

#include "ass_io.h"
#include "document.h"
#include "project.h"

#include "../ass_dialogue.h"
#include "../ass_file.h"
#include "../ass_override.h"
#include "../ass_style.h"

#include <boost/algorithm/string/predicate.hpp>

namespace subbl {

namespace {
struct Walker {
	std::string from, to;
	bool replace = false;
	bool found = false;

	static void Process(std::string const& tag, AssOverrideParameter *param, void *user) {
		auto *self = static_cast<Walker *>(user);
		if (tag == "\\r" && param->GetType() == VariableDataType::TEXT && param->Get<std::string>() == self->from) {
			if (self->replace) param->Set(self->to);
			else self->found = true;
		}
	}

	void Run(AssFile &ass) {
		found = false;
		for (auto &diag : ass.Events) {
			if (diag.Style == from) {
				if (replace) diag.Style = to;
				else found = true;
			}
			auto blocks = diag.ParseTags();
			for (auto &block : blocks)
				if (block->GetType() == AssBlockType::OVERRIDE)
					static_cast<AssDialogueBlockOverride *>(block.get())->ProcessParameters(&Walker::Process, this);
			if (replace) diag.UpdateText(blocks);
			if (found) return;
		}
	}
};
}

bool StyleIsUsed(Document const& doc, std::string const& name) {
	Walker w;
	w.from = name;
	w.Run(const_cast<AssFile &>(doc.Ass()));   // read-only walk (replace is off)
	return w.found;
}

void ReplaceStyleUsage(Document &doc, std::string const& from, std::string const& to) {
	Walker w;
	w.from = from;
	w.to = to;
	w.replace = true;
	w.Run(doc.Edit());
}

StyleApply ApplyStyle(Document &doc, std::string const& original, AssStyle const& edited, bool rename_usage) {
	AssFile &ass = doc.Edit();
	AssStyle *current = original.empty() ? nullptr : ass.GetStyle(original);
	AssStyle *existing = ass.GetStyle(edited.name);
	if (existing && existing != current) return StyleApply::NameConflict;

	bool did_rename = false;
	if (current && original != edited.name && rename_usage) {
		ReplaceStyleUsage(doc, original, edited.name);
		did_rename = true;
	}
	if (current) {
		*current = edited;
		current->UpdateData();
	}
	else {
		auto *added = new AssStyle(edited);
		added->UpdateData();
		ass.Styles.push_back(*added);
	}
	doc.Commit("style change", did_rename ? DocumentChange::Kind::Everything : DocumentChange::Kind::Styles);
	return StyleApply::Ok;
}

void PutStyle(AssFile &ass, AssStyle const& style) {
	if (AssStyle *existing = ass.GetStyle(style.name)) {
		*existing = style;
		existing->UpdateData();
	}
	else {
		auto *added = new AssStyle(style);
		added->UpdateData();
		ass.Styles.push_back(*added);
	}
}

void DeleteStyles(Document &doc, std::vector<std::string> const& names) {
	AssFile &ass = doc.Edit();
	for (auto const& name : names)
		if (AssStyle *s = ass.GetStyle(name)) delete s;
	doc.Commit("style delete", DocumentChange::Kind::Styles);
}

void ReorderStyles(Document &doc, std::vector<std::string> const& order) {
	AssFile &ass = doc.Edit();
	std::vector<AssStyle *> moved;
	for (auto const& name : order)
		if (AssStyle *s = ass.GetStyle(name)) moved.push_back(s);
	for (AssStyle *s : moved) s->unlink();
	for (AssStyle *s : moved) ass.Styles.push_back(*s);
	doc.Commit("style move", DocumentChange::Kind::Styles);
}

std::vector<AssStyle> StylesOfFile(std::string const& bytes, bool project, std::string &error) {
	std::vector<AssStyle> out;
	std::string text = bytes;
	if (project) {
		auto loaded = LoadProject(bytes, error);
		if (!loaded) return out;
		text = loaded->script;
	}
	AssFile temp;
	Preserved keep;
	if (!ParseScript(text, temp, keep, error)) return out;
	for (auto &style : temp.Styles) out.push_back(style);
	return out;
}

}
