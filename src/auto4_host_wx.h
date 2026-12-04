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

/// @file auto4_host_wx.h
/// @brief Automation4::Host implementation on top of agi::Context

#pragma once

#include "auto4_host.h"

namespace agi { struct Context; }

namespace Automation4 {
/// Context-free services on top of wxWidgets
class WxServices : public Services {
public:
	void Warn(std::string const& message) override;
	void Error(std::string const& message) override;
	bool Confirm(std::string const& title, std::string const& message, std::string const& ok_label, std::string const& cancel_label) override;
	std::string Translate(std::string const& msgid) const override;
	std::string GetClipboard() override;
	bool SetClipboard(std::string const& text) override;
	bool TextExtents(AssStyle *style, std::string const& text, double& width, double& height, double& descent, double& extlead) override;
};

class WxHost final : public Host {
	agi::Context *c;
	WxServices svc;

public:
	explicit WxHost(agi::Context *c) : c(c) { }

	AssFile& Ass() override;
	agi::Path& Paths() override;
	agi::fs::path SubtitleFilename() const override;

	AssDialogue *ActiveLine() const override;
	std::set<AssDialogue *> const& SelectedLines() const override;
	void SetSelection(std::set<AssDialogue *> selection, AssDialogue *active) override;
	void Commit(std::string const& description, int modification_type) override;
	bool Status(std::string const& text, int timeout_ms) override;

	void Warn(std::string const& message) override { svc.Warn(message); }
	void Error(std::string const& message) override { svc.Error(message); }
	bool Confirm(std::string const& title, std::string const& message, std::string const& ok_label, std::string const& cancel_label) override { return svc.Confirm(title, message, ok_label, cancel_label); }
	std::string Translate(std::string const& msgid) const override { return svc.Translate(msgid); }
	std::string GetClipboard() override { return svc.GetClipboard(); }
	bool SetClipboard(std::string const& text) override { return svc.SetClipboard(text); }
	bool TextExtents(AssStyle *style, std::string const& text, double& width, double& height, double& descent, double& extlead) override { return svc.TextExtents(style, text, width, height, descent, extlead); }

	std::optional<VideoInfo> Video() const override;
	bool HasTimecodes() const override;
	int FrameAtTime(int ms, agi::vfr::Time type) const override;
	int TimeAtFrame(int frame, agi::vfr::Time type) const override;
	std::vector<int> Keyframes() const override;
	std::optional<std::pair<int, int>> AudioSelection() const override;
};

/// One persistent WxHost per Context. The Lua state keeps a pointer to it, as it
/// previously kept a pointer to the Context, so it must outlive any single call.
WxHost& WxHostFor(agi::Context *c);
}
