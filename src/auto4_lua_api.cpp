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

/// @file auto4_lua_api.cpp
/// @brief The wx-free part of the Automation 4 `aegisub` Lua API
///
/// Moved out of auto4_lua.cpp so that Aegisub's host and the headless Subbl host share it.

#include "auto4_lua_api.h"

#include "ass_file.h"
#include "ass_style.h"
#include "auto4_host.h"
#include "auto4_lua.h"
#include "options.h"
#include "version.h"

#include <libaegisub/format.h>
#include <libaegisub/lua/ffi.h>
#include <libaegisub/lua/utils.h>
#include <libaegisub/path.h>

#include <boost/algorithm/string/case_conv.hpp>
#include <memory>
#include <optional>
#include <typeinfo>

using namespace agi::lua;

namespace {
	void set_host(lua_State *L, Automation4::Host *host)
	{
		push_value(L, (void *)host);
		lua_setfield(L, LUA_REGISTRYINDEX, "project_context");
	}

	/// The host for the current document, or null if no document is set (e.g. at load time)
	Automation4::Host *get_host(lua_State *L)
	{
		lua_getfield(L, LUA_REGISTRYINDEX, "project_context");
		if (!lua_islightuserdata(L, -1)) {
			lua_pop(L, 1);
			return nullptr;
		}
		auto host = static_cast<Automation4::Host *>(lua_touserdata(L, -1));
		lua_pop(L, 1);
		return host;
	}

	/// Services for the current document if there is one, otherwise the defaults
	Automation4::Services& services(lua_State *L)
	{
		if (auto host = get_host(L)) return *host;
		return Automation4::DefaultServices();
	}

	int get_file_name(lua_State *L)
	{
		auto host = get_host(L);
		if (host && !host->SubtitleFilename().empty())
			push_value(L, host->SubtitleFilename().filename());
		else
			lua_pushnil(L);
		return 1;
	}

	/// Push the table for aegisub.version
	void push_version(lua_State *L)
	{
		lua_createtable(L, 0, 5);
		set_field(L, "string", GetVersionNumber());
		auto numbers = GetVersionNumbers();
		set_field(L, "major", numbers[0]);
		set_field(L, "minor", numbers[1]);
		set_field(L, "patch", numbers[2]);
		// Unknown when built from a shallow clone
		if (int build = GetSVNRevision())
			set_field(L, "build", build);
	}

	int get_translation(lua_State *L)
	{
		push_value(L, services(L).Translate(check_string(L, 1)));
		return 1;
	}

	char *clipboard_get()
	{
		std::string data = Automation4::DefaultServices().GetClipboard();
		if (data.empty())
			return nullptr;
		return strndup(data);
	}

	bool clipboard_set(const char *str)
	{
		return Automation4::DefaultServices().SetClipboard(str);
	}

	int clipboard_init(lua_State *L)
	{
		agi::lua::register_lib_table(L, {}, "get", clipboard_get, "set", clipboard_set);
		return 1;
	}

	int raise_warning_onload(lua_State *L)
	{
		lua_getfield(L, LUA_REGISTRYINDEX, "warnings");
		if (lua_isnil(L, -1)) {
			lua_pop(L, 1);
			lua_newtable(L);
			lua_pushvalue(L, -1);
			lua_setfield(L, LUA_REGISTRYINDEX, "warnings");
		}
		lua_pushvalue(L, -2);
		lua_rawseti(L, -2, lua_objlen(L, -2) + 1);
		lua_pop(L, 2);
		return 0;
	}

	int raise_warning_postload(lua_State *L)
	{
		std::string message = check_string(L, -1);
		lua_pop(L, 1);

		lua_getfield(L, LUA_REGISTRYINDEX, "filename");
		std::string filename = check_string(L, -1);
		lua_pop(L, 1);

		services(L).Warn(agi::format(services(L).Translate("Warning in Automation script '%s':\n%s").c_str(), filename, message));
		return 0;
	}

	int frame_from_ms(lua_State *L)
	{
		auto host = get_host(L);
		int ms = lua_tointeger(L, -1);
		lua_pop(L, 1);
		if (host && host->HasTimecodes())
			push_value(L, host->FrameAtTime(ms, agi::vfr::START));
		else
			lua_pushnil(L);

		return 1;
	}

	int ms_from_frame(lua_State *L)
	{
		auto host = get_host(L);
		int frame = lua_tointeger(L, -1);
		lua_pop(L, 1);
		if (host && host->HasTimecodes())
			push_value(L, host->TimeAtFrame(frame, agi::vfr::START));
		else
			lua_pushnil(L);
		return 1;
	}

	int video_size(lua_State *L)
	{
		auto host = get_host(L);
		if (auto video = host ? host->Video() : std::nullopt) {
			push_value(L, video->width);
			push_value(L, video->height);
			push_value(L, video->aspect_ratio_value);
			push_value(L, video->aspect_ratio_type);
			return 4;
		}
		else {
			lua_pushnil(L);
			return 1;
		}
	}

	int get_keyframes(lua_State *L)
	{
		if (auto host = get_host(L))
			push_value(L, host->Keyframes());
		else
			lua_pushnil(L);
		return 1;
	}

	int decode_path(lua_State *L)
	{
		std::string path = check_string(L, 1);
		lua_pop(L, 1);
		if (auto host = get_host(L))
			push_value(L, host->Paths().Decode(path));
		else
			push_value(L, config::path->Decode(path));
		return 1;
	}

	int cancel_script(lua_State *L)
	{
		lua_pushnil(L);
		throw error_tag();
	}

	int lua_text_textents(lua_State *L)
	{
		argcheck(L, !!lua_istable(L, 1), 1, "");
		argcheck(L, !!lua_isstring(L, 2), 2, "");

		// have to check that it looks like a style table before actually converting
		// if it's a dialogue table then an active AssFile object is required
		{
			lua_getfield(L, 1, "class");
			std::string actual_class{lua_tostring(L, -1)};
			boost::to_lower(actual_class);
			if (actual_class != "style")
				return error(L, "Not a style entry");
			lua_pop(L, 1);
		}

		lua_pushvalue(L, 1);
		std::unique_ptr<AssEntry> et(Automation4::LuaAssFile::LuaToAssEntry(L));
		lua_pop(L, 1);

		AssEntry *etp = et.get();	// Shut up a compiler warning
		if (typeid(*etp) != typeid(AssStyle))
			return error(L, "Not a style entry");

		double width, height, descent, extlead;
		int result;

		result = services(L).TextExtents(static_cast<AssStyle*>(etp), check_string(L, 2), width, height, descent, extlead);
		if (!result)
			return error(L, "Some internal error occurred calculating text_extents");

		push_value(L, width);
		push_value(L, height);
		push_value(L, descent);
		push_value(L, extlead);
		return 4;
	}

	int lua_get_audio_selection(lua_State *L)
	{
		auto host = get_host(L);
		auto range = host ? host->AudioSelection() : std::nullopt;
		if (!range) {
			lua_pushnil(L);
			return 1;
		}
		push_value(L, range->first);
		push_value(L, range->second);
		return 2;
	}

	int lua_set_status_text(lua_State *L)
	{
		auto host = get_host(L);
		std::string text = check_string(L, 1);
		lua_pop(L, 1);
		if (!host || !host->Status(text, 10000)) {
			lua_pushnil(L);
			return 1;
		}
		return 0;
	}

	int project_properties(lua_State *L)
	{
		auto host = get_host(L);
		if (!host)
			lua_pushnil(L);
		else {
			lua_createtable(L, 0, 14);
#define PUSH_FIELD(name) set_field(L, #name, host->Ass().Properties.name)
			PUSH_FIELD(automation_scripts);
			PUSH_FIELD(export_filters);
			PUSH_FIELD(export_encoding);
			PUSH_FIELD(style_storage);
			PUSH_FIELD(video_zoom);
			PUSH_FIELD(ar_value);
			PUSH_FIELD(scroll_position);
			PUSH_FIELD(active_row);
			PUSH_FIELD(ar_mode);
			PUSH_FIELD(video_position);
#undef PUSH_FIELD
			set_field(L, "audio_file", host->Paths().MakeAbsolute(host->Ass().Properties.audio_file, "?script"));
			set_field(L, "video_file", host->Paths().MakeAbsolute(host->Ass().Properties.video_file, "?script"));
			set_field(L, "timecodes_file", host->Paths().MakeAbsolute(host->Ass().Properties.timecodes_file, "?script"));
			set_field(L, "keyframes_file", host->Paths().MakeAbsolute(host->Ass().Properties.keyframes_file, "?script"));
		}
		return 1;
	}
}

namespace Automation4 {
namespace {
struct NullServices final : Services {
	void Warn(std::string const&) override { }
	void Error(std::string const&) override { }
	bool Confirm(std::string const&, std::string const&, std::string const&, std::string const&) override { return false; }
	bool TextExtents(AssStyle *, std::string const&, double&, double&, double&, double&) override { return false; }
};
Services *default_services = nullptr;
}

Services& DefaultServices() {
	static NullServices null_services;
	return default_services ? *default_services : null_services;
}
void SetDefaultServices(Services *services) { default_services = services; }

void SetHost(lua_State *L, Host *host) { set_host(L, host); }
Host *GetHost(lua_State *L) { return get_host(L); }
Services& ServicesFor(lua_State *L) { return services(L); }

void FillApi(lua_State *L)
{
	set_field<lua_text_textents>(L, "text_extents");
	set_field<frame_from_ms>(L, "frame_from_ms");
	set_field<ms_from_frame>(L, "ms_from_frame");
	set_field<video_size>(L, "video_size");
	set_field<get_keyframes>(L, "keyframes");
	set_field<decode_path>(L, "decode_path");
	set_field<cancel_script>(L, "cancel");
	set_field(L, "lua_automation_version", 4);
	push_version(L);
	lua_setfield(L, -2, "version");
	set_field<clipboard_init>(L, "__init_clipboard");
	set_field<raise_warning_onload>(L, "__raise_warning");
	set_field<get_file_name>(L, "file_name");
	set_field<get_translation>(L, "gettext");
	set_field<project_properties>(L, "project_properties");
	set_field<lua_get_audio_selection>(L, "get_audio_selection");
	set_field<lua_set_status_text>(L, "set_status_text");
}

void SetPostloadWarning(lua_State *L)
{
	set_field<raise_warning_postload>(L, "__raise_warning");
}
}
