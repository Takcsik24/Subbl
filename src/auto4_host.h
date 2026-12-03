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

/// @file auto4_host.h
/// @brief wx-free interface between the Automation host and the application (Subbl headless spike)
///
/// Step 1 of docs/subbl/spike-headless/HOSTCONTEXT.md. Not used by the Lua host yet.

#pragma once

#include <libaegisub/fs.h>
#include <libaegisub/vfr.h>

#include <optional>
#include <set>
#include <string>
#include <utility>
#include <vector>

class AssDialogue;
class AssFile;
class AssStyle;
namespace agi { class Path; }

namespace Automation4 {
class DialogRunner;

/// Video frame information as exposed to Lua (aegisub.video_size)
struct VideoInfo {
	int width = 0;
	int height = 0;
	double aspect_ratio_value = 0;
	int aspect_ratio_type = 0;
};

struct Host {
	virtual ~Host() = default;

	// Document
	virtual AssFile& Ass() = 0;
	virtual agi::Path& Paths() = 0;
	/// Empty if the subtitles have not been saved
	virtual agi::fs::path SubtitleFilename() const = 0;

	// Selection
	virtual AssDialogue *ActiveLine() const = 0;
	virtual std::set<AssDialogue *> const& SelectedLines() const = 0;
	virtual void SetSelection(std::set<AssDialogue *> selection, AssDialogue *active) = 0;

	// Messages
	virtual void Warn(std::string const& message) = 0;
	virtual void Error(std::string const& message) = 0;
	/// Ask an OK/Cancel question. Returns true for OK. Headless hosts may return false.
	virtual bool Confirm(std::string const& title, std::string const& message, std::string const& ok_label, std::string const& cancel_label) = 0;
	virtual void Status(std::string const& text, int timeout_ms) { (void)text; (void)timeout_ms; }

	// Services
	virtual std::string Translate(std::string const& msgid) const { return msgid; }
	virtual bool SetClipboard(std::string const& text) { (void)text; return false; }
	virtual bool TextExtents(AssStyle *style, std::string const& text, double& width, double& height, double& descent, double& extlead) = 0;

	// Optional capabilities. The defaults mean "not available", which is what
	// Aegisub already reports to Lua scripts when no video or audio is loaded.
	virtual std::optional<VideoInfo> Video() const { return std::nullopt; }
	virtual bool HasTimecodes() const { return false; }
	virtual int FrameAtTime(int ms, agi::vfr::Time type) const { (void)ms; (void)type; return 0; }
	virtual int TimeAtFrame(int frame, agi::vfr::Time type) const { (void)frame; (void)type; return 0; }
	virtual std::vector<int> Keyframes() const { return {}; }
	virtual std::optional<std::pair<int, int>> AudioSelection() const { return std::nullopt; }

	/// Null when there is no UI; script dialogs then count as cancelled
	virtual DialogRunner *Dialogs() { return nullptr; }
};
}
