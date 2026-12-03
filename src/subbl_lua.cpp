// Copyright (c) 2005-2009, Rodrigo Braz Monteiro, Niels Martin Hansen
// All rights reserved.
//
// Redistribution and use in source and binary forms, with or without
// modification, are permitted provided that the following conditions are met:
//
//   * Redistributions of source code must retain the above copyright notice,
//     this list of conditions and the following disclaimer.
//   * Redistributions in binary form must reproduce the above copyright notice,
//     this list of conditions and the following disclaimer in the documentation
//     and/or other materials provided with the distribution.
//   * Neither the name of the Aegisub Group nor the names of its contributors
//     may be used to endorse or promote products derived from this software
//     without specific prior written permission.
//
// THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS"
// AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE
// IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE
// ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS BE
// LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
// CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
// SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS
// INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN
// CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE)
// ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE
// POSSIBILITY OF SUCH DAMAGE.
//
// Aegisub Project http://www.aegisub.org/

/// @file subbl_lua.cpp
/// @brief Headless Automation 4 host used by the Subbl spike: loads an .ass file,
///        runs a Lua macro on it with no wxWidgets, video or audio, writes the result.
///
/// Usage:
///   subbl-lua --list <script.lua> <include dir>
///   subbl-lua <in.ass> <script.lua> <macro name> <out.ass> <include dir>
///
/// Limits (spike): no export filters, no script dialogs, no text extents, undo points
/// are counted but not kept, only ASS v4+ files without attachments are written back.

#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_info.h"
#include "ass_parser.h"
#include "ass_style.h"
#include "auto4_host.h"
#include "auto4_lua.h"
#include "auto4_lua_api.h"
#include "options.h"

#include <libaegisub/dispatch.h>
#include <libaegisub/fs.h>
#include <libaegisub/log.h>
#include <libaegisub/lua/modules.h>
#include <libaegisub/lua/script_reader.h>
#include <libaegisub/lua/utils.h>
#include <libaegisub/path.h>

#include <algorithm>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

extern "C" {
#include <lua.h>
#include <lauxlib.h>
}

// The application globals declared in options.h. Nothing in the headless host
// uses options, so they stay empty except for the path object.
namespace config {
	agi::Options *opt = nullptr;
	agi::MRUManager *mru = nullptr;
	agi::Path *path = nullptr;
	Automation4::AutoloadScriptManager *global_scripts = nullptr;
}

using namespace agi::lua;

namespace {
struct ConsoleServices : Automation4::Services {
	void Warn(std::string const& message) override { std::fprintf(stderr, "warning: %s\n", message.c_str()); }
	void Error(std::string const& message) override { std::fprintf(stderr, "error: %s\n", message.c_str()); }
	bool Confirm(std::string const&, std::string const&, std::string const&, std::string const&) override { return false; }
	bool TextExtents(AssStyle *, std::string const&, double&, double&, double&, double&) override { return false; }
};

class HeadlessHost final : public Automation4::Host {
	AssFile ass;
	agi::Path paths;
	agi::fs::path filename;
	ConsoleServices console;
	std::set<AssDialogue *> selection;
	AssDialogue *active = nullptr;

public:
	int undo_points = 0;

	HeadlessHost(agi::fs::path const& filename) : filename(filename) { }

	AssFile& Ass() override { return ass; }
	agi::Path& Paths() override { return paths; }
	agi::fs::path SubtitleFilename() const override { return filename; }

	AssDialogue *ActiveLine() const override { return active; }
	std::set<AssDialogue *> const& SelectedLines() const override { return selection; }
	void SetSelection(std::set<AssDialogue *> sel, AssDialogue *act) override { selection = std::move(sel); active = act; }
	void Commit(std::string const&, int) override { ++undo_points; }

	void Warn(std::string const& m) override { console.Warn(m); }
	void Error(std::string const& m) override { console.Error(m); }
	bool Confirm(std::string const& a, std::string const& b, std::string const& c, std::string const& d) override { return console.Confirm(a, b, c, d); }
	bool TextExtents(AssStyle *s, std::string const& t, double& w, double& h, double& d, double& e) override { return console.TextExtents(s, t, w, h, d, e); }

	/// Select every dialogue line, the first one active
	void SelectAll() {
		selection.clear();
		for (auto& line : ass.Events) selection.insert(&line);
		active = ass.Events.empty() ? nullptr : &ass.Events.front();
	}

	/// 1-based row numbers as Lua sees them: info, then styles, then events
	std::vector<int> SelectedRows() {
		int offset = ass.Info.size() + ass.Styles.size();
		std::vector<int> rows;
		int i = 0;
		for (auto& line : ass.Events) {
			++i;
			if (selection.count(&line)) rows.push_back(offset + i);
		}
		return rows;
	}
	int ActiveRow() {
		int offset = ass.Info.size() + ass.Styles.size(), i = 0;
		for (auto& line : ass.Events) {
			++i;
			if (&line == active) return offset + i;
		}
		return 0;
	}
};

bool read_ass(std::string const& path, AssFile *target) {
	std::ifstream in(path, std::ios::binary);
	if (!in) return false;
	std::string line;
	bool first = true;
	AssParser parser(target, 1);
	while (std::getline(in, line)) {
		if (!line.empty() && line.back() == '\r') line.pop_back();
		if (first && line.compare(0, 3, "\xEF\xBB\xBF") == 0) line.erase(0, 3);
		first = false;
		parser.AddLine(line);
	}
	return true;
}

bool write_ass(std::string const& path, AssFile &ass) {
	std::ofstream out(path, std::ios::binary);
	if (!out) return false;
	out << "[Script Info]\n; Script processed by subbl-lua (Subbl headless spike)\n";
	for (auto& info : ass.Info) out << info.GetEntryData() << "\n";
	out << "\n[V4+ Styles]\nFormat: Name, Fontname, Fontsize, PrimaryColour, SecondaryColour, OutlineColour, BackColour, Bold, Italic, Underline, StrikeOut, ScaleX, ScaleY, Spacing, Angle, BorderStyle, Outline, Shadow, Alignment, MarginL, MarginR, MarginV, Encoding\n";
	for (auto& style : ass.Styles) out << style.GetEntryData() << "\n";
	out << "\n[Events]\nFormat: Layer, Start, End, Style, Name, MarginL, MarginR, MarginV, Effect, Text\n";
	for (auto& event : ass.Events) out << event.GetEntryData() << "\n";
	return true;
}

struct Macro {
	std::string name, description;
	int run_ref = LUA_NOREF;
	int validate_ref = LUA_NOREF;
	int active_ref = LUA_NOREF;
};
std::vector<Macro> macros;

int register_macro(lua_State *L) {
	Macro m;
	m.name = check_string(L, 1);
	m.description = get_string_or_default(L, 2);
	luaL_checktype(L, 3, LUA_TFUNCTION);
	lua_pushvalue(L, 3);
	m.run_ref = luaL_ref(L, LUA_REGISTRYINDEX);
	if (lua_isfunction(L, 4)) {
		lua_pushvalue(L, 4);
		m.validate_ref = luaL_ref(L, LUA_REGISTRYINDEX);
	}
	if (lua_isfunction(L, 5)) {
		lua_pushvalue(L, 5);
		m.active_ref = luaL_ref(L, LUA_REGISTRYINDEX);
	}
	macros.push_back(std::move(m));
	return 0;
}

int register_filter(lua_State *) { return 0; } // export filters are not supported headless

// Stand-ins for the progress sink and debug output that Aegisub installs per run
const char *runtime_prelude = R"LUA(
local unpack = unpack or table.unpack
aegisub.progress = {
	set = function() end, task = function() end, title = function() end,
	is_cancelled = function() return false end,
}
aegisub.debug = {
	out = function(...)
		local a = {...}
		if type(a[1]) == "number" then table.remove(a, 1) end
		io.stderr:write(string.format(unpack(a)), "\n")
	end,
}
aegisub.log = aegisub.debug.out
)LUA";

lua_State *load_script(std::string const& script, std::string const& include_dir, std::string &error) {
	lua_State *L = luaL_newstate();
	if (!L) { error = "could not create Lua state"; return nullptr; }

	agi::fs::path cache(std::filesystem::temp_directory_path() / "subbl-lua-cache");
	preload_modules(L);
	if (!Install(L, {include_dir}, include_dir, cache)) {
		error = get_string_or_default(L, -1);
		lua_close(L);
		return nullptr;
	}

	lua_pushstring(L, "aegisub");
	lua_createtable(L, 0, 20);
	set_field<register_macro>(L, "register_macro");
	set_field<register_filter>(L, "register_filter");
	Automation4::FillApi(L);
	lua_settable(L, LUA_GLOBALSINDEX);

	if (luaL_dostring(L, runtime_prelude)) {
		error = get_string_or_default(L, -1);
		lua_close(L);
		return nullptr;
	}

	lua_pushcclosure(L, add_stack_trace, 0);
	if (!LoadFile(L, script)) {
		error = get_string_or_default(L, -1);
		lua_close(L);
		return nullptr;
	}
	if (lua_pcall(L, 0, 0, -2)) {
		error = get_string_or_default(L, -1);
		lua_close(L);
		return nullptr;
	}
	lua_pop(L, 1); // error handler
	return L;
}

/// Mirrors LuaCommand::operator() in auto4_lua.cpp, without threads, dialogs or selection write-back
bool run_macro(lua_State *L, Macro const& m, HeadlessHost &host, std::string &error) {
	Automation4::SetHost(L, &host);

	lua_pushcclosure(L, add_stack_trace, 0);
	lua_rawgeti(L, LUA_REGISTRYINDEX, m.run_ref);
	auto subs = new Automation4::LuaAssFile(L, &host.Ass(), true, true, [&host](std::string const& desc, int type) {
		host.Commit(desc, type);
	});
	push_value(L, host.SelectedRows());
	push_value(L, host.ActiveRow());

	if (lua_pcall(L, 3, 2, -5)) {
		error = get_string_or_default(L, -1);
		lua_pop(L, 2);
		subs->Cancel();
		return false;
	}
	lua_remove(L, -3); // error handler
	subs->ProcessingComplete(m.name);
	lua_pop(L, 2);
	return true;
}
}

int main(int argc, char **argv) {
	agi::dispatch::Init([](agi::dispatch::Thunk) { });
	agi::log::log = new agi::log::LogSink;

	std::string error;
	if (argc == 4 && std::string(argv[1]) == "--list") {
		lua_State *L = load_script(argv[2], argv[3], error);
		if (!L) { std::fprintf(stderr, "failed to load script: %s\n", error.c_str()); return 1; }
		for (auto const& m : macros) std::printf("%s\t%s\n", m.name.c_str(), m.description.c_str());
		lua_close(L);
		return 0;
	}
	if (argc != 6) {
		std::fprintf(stderr, "usage: subbl-lua --list <script.lua> <include dir>\n       subbl-lua <in.ass> <script.lua> <macro name> <out.ass> <include dir>\n");
		return 2;
	}

	agi::Path path;
	config::path = &path;

	HeadlessHost host(agi::fs::path(std::filesystem::path(argv[1]).filename()));
	if (!read_ass(argv[1], &host.Ass())) { std::fprintf(stderr, "cannot read %s\n", argv[1]); return 1; }
	host.SelectAll();

	lua_State *L = load_script(argv[2], argv[5], error);
	if (!L) { std::fprintf(stderr, "failed to load script: %s\n", error.c_str()); return 1; }

	auto it = std::find_if(macros.begin(), macros.end(), [&](Macro const& m) { return m.name == argv[3]; });
	if (it == macros.end()) { std::fprintf(stderr, "no macro named %s\n", argv[3]); lua_close(L); return 1; }

	if (!run_macro(L, *it, host, error)) { std::fprintf(stderr, "macro failed: %s\n", error.c_str()); lua_close(L); return 1; }
	std::fprintf(stderr, "ran '%s', %d undo point(s)\n", argv[3], host.undo_points);
	lua_close(L);

	if (!write_ass(argv[4], host.Ass())) { std::fprintf(stderr, "cannot write %s\n", argv[4]); return 1; }
	return 0;
}
