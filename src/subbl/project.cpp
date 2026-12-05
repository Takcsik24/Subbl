#include "project.h"

#include <algorithm>

namespace subbl {

namespace {
const char *kScriptName = "script.ass";
const char *kJsonName = "project.json";

bool IsKnownKey(std::string const& key) {
	return key == "version" || key == "slot_ms" || key == "pages" || key == "chapters" || key == "editor";
}

bool Validate(Project const& p, std::string &error) {
	for (size_t i = 0; i < p.pages.size(); ++i) {
		auto const& page = p.pages[i];
		if (page.width <= 0 || page.height <= 0) { error = "page " + std::to_string(i + 1) + " has no valid size"; return false; }
		if (page.source.empty()) { error = "page " + std::to_string(i + 1) + " has no image"; return false; }
		if (page.embedded && !p.FindFile(page.source)) { error = "embedded image missing: " + page.source; return false; }
	}
	for (auto const& chapter : p.chapters)
		if (chapter.page < 0 || size_t(chapter.page) >= p.pages.size()) { error = "chapter \"" + chapter.title + "\" points outside the pages"; return false; }
	for (auto const& file : p.files)
		if (file.name == kScriptName || file.name == kJsonName) { error = "reserved entry name: " + file.name; return false; }
	return true;
}
}

PageLayout Project::Layout() const {
	std::vector<Page> sizes;
	for (auto const& page : pages) sizes.push_back({page.width, page.height});
	return PageLayout(std::move(sizes));
}

ZipEntry const* Project::FindFile(std::string const& name) const {
	for (auto const& file : files)
		if (file.name == name) return &file;
	return nullptr;
}

std::optional<std::string> SaveProject(Project const& project, std::string &error) {
	if (!Validate(project, error)) return std::nullopt;

	json::Value root(json::Value::Object{});
	root.Set("version", kProjectVersion);
	root.Set("slot_ms", kSlotMs);

	json::Value pages(json::Value::Array{});
	for (auto const& page : project.pages) {
		json::Value p(json::Value::Object{});
		p.Set("name", page.name);
		p.Set("source", page.source);
		p.Set("embedded", page.embedded);
		p.Set("width", page.width);
		p.Set("height", page.height);
		if (page.strip) p.Set("strip", page.strip);
		pages.Push(std::move(p));
	}
	root.Set("pages", std::move(pages));

	json::Value chapters(json::Value::Array{});
	for (auto const& chapter : project.chapters) {
		json::Value c(json::Value::Object{});
		c.Set("page", chapter.page);
		c.Set("title", chapter.title);
		chapters.Push(std::move(c));
	}
	root.Set("chapters", std::move(chapters));

	json::Value editor(json::Value::Object{});
	editor.Set("zoom", project.editor.zoom);
	editor.Set("number_boxes", project.editor.number_boxes);
	editor.Set("linked_move", project.editor.linked_move);
	editor.Set("selected_line", project.editor.selected_line);
	editor.Set("page_spacing", project.editor.page_spacing);
	editor.Set("link_images", project.editor.link_images);
	root.Set("editor", std::move(editor));

	for (auto const& member : project.extra.AsObject())
		if (!IsKnownKey(member.first)) root.Set(member.first, member.second);

	std::vector<ZipEntry> entries;
	entries.push_back({kScriptName, project.script});
	entries.push_back({kJsonName, json::Dump(root, 2)});
	for (auto const& file : project.files) entries.push_back(file);
	return WriteZip(entries, error);
}

std::optional<Project> LoadProject(std::string const& bytes, std::string &error) {
	auto entries = ReadZip(bytes, error);
	if (!entries) return std::nullopt;

	Project project;
	std::optional<std::string> json_text;
	bool have_script = false;
	for (auto& entry : *entries) {
		if (entry.name == kScriptName) { project.script = std::move(entry.data); have_script = true; }
		else if (entry.name == kJsonName) json_text = std::move(entry.data);
		else project.files.push_back(std::move(entry));
	}
	if (!have_script) { error = "the project has no script.ass"; return std::nullopt; }
	if (!json_text) { error = "the project has no project.json"; return std::nullopt; }

	std::string parse_error;
	auto root = json::Parse(*json_text, parse_error);
	if (!root || root->type() != json::Value::Type::Object) {
		error = "project.json is not valid: " + (root ? std::string("not an object") : parse_error);
		return std::nullopt;
	}

	auto const* version = root->Find("version");
	if (!version || !version->IsNumber()) { error = "project.json has no version"; return std::nullopt; }
	if (version->AsInt() > kProjectVersion || version->AsInt() < 1) {
		error = "unsupported project version " + std::to_string(version->AsInt());
		return std::nullopt;
	}

	if (auto const* pages = root->Find("pages")) {
		for (auto const& p : pages->AsArray()) {
			PageInfo page;
			if (auto const* v = p.Find("name")) page.name = v->AsString();
			if (auto const* v = p.Find("source")) page.source = v->AsString();
			if (auto const* v = p.Find("embedded")) page.embedded = v->AsBool();
			if (auto const* v = p.Find("width")) page.width = int(v->AsInt());
			if (auto const* v = p.Find("height")) page.height = int(v->AsInt());
			if (auto const* v = p.Find("strip")) page.strip = int(v->AsInt());
			project.pages.push_back(std::move(page));
		}
	}
	if (auto const* chapters = root->Find("chapters")) {
		for (auto const& c : chapters->AsArray()) {
			Chapter chapter;
			if (auto const* v = c.Find("page")) chapter.page = int(v->AsInt());
			if (auto const* v = c.Find("title")) chapter.title = v->AsString();
			project.chapters.push_back(std::move(chapter));
		}
	}
	if (auto const* editor = root->Find("editor")) {
		if (auto const* v = editor->Find("zoom")) project.editor.zoom = v->AsDouble(1.0);
		if (auto const* v = editor->Find("number_boxes")) project.editor.number_boxes = v->AsBool(true);
		if (auto const* v = editor->Find("linked_move")) project.editor.linked_move = v->AsBool(false);
		if (auto const* v = editor->Find("selected_line")) project.editor.selected_line = int(v->AsInt(-1));
		if (auto const* v = editor->Find("link_images")) project.editor.link_images = v->AsBool(false);
		if (auto const* v = editor->Find("page_spacing")) project.editor.page_spacing = std::max(0, int(v->AsInt(0)));
	}
	for (auto const& member : root->AsObject())
		if (!IsKnownKey(member.first)) project.extra.Set(member.first, member.second);

	if (!Validate(project, error)) return std::nullopt;
	return project;
}

}
