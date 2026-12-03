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

/// @file auto4_host_wx.cpp
/// @brief Automation4::Host implementation on top of agi::Context

#include "auto4_host_wx.h"

#include "ass_file.h"
#include "async_video_provider.h"
#include "audio_controller.h"
#include "audio_timing.h"
#include "auto4_base.h"
#include "compat.h"
#include "frame_main.h"
#include "include/aegisub/context.h"
#include "project.h"
#include "selection_controller.h"
#include "subs_controller.h"
#include "time_range.h"
#include "utils.h"
#include "video_controller.h"

#include <libaegisub/dispatch.h>
#include <libaegisub/path.h>

#include <map>
#include <memory>

#include <wx/clipbrd.h>
#include <wx/intl.h>
#include <wx/log.h>
#include <wx/msgdlg.h>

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

namespace {
// Registers the wx services for use when no document is open
struct RegisterWxServices {
	WxServices services;
	RegisterWxServices() { SetDefaultServices(&services); }
} register_wx_services;
}

void WxServices::Warn(std::string const& message) { wxLogWarning("%s", to_wx(message)); }
void WxServices::Error(std::string const& message) { wxLogError("%s", to_wx(message)); }

bool WxServices::Confirm(std::string const& title, std::string const& message, std::string const& ok_label, std::string const& cancel_label) {
	wxMessageDialog dlg(nullptr, to_wx(message), to_wx(title), wxICON_WARNING | wxOK | wxCANCEL | wxCANCEL_DEFAULT | wxCENTRE);
	dlg.SetOKCancelLabels(to_wx(ok_label), to_wx(cancel_label));
	return dlg.ShowModal() == wxID_OK;
}

std::string WxServices::Translate(std::string const& msgid) const {
	return from_wx(wxGetTranslation(wxString::FromUTF8(msgid.c_str())));
}

std::string WxServices::GetClipboard() {
	std::string data;
	agi::dispatch::Main().Sync([&] { data = ::GetClipboard(); });
	return data;
}

bool WxServices::SetClipboard(std::string const& text) {
	bool succeeded = false;
	agi::dispatch::Main().Sync([&] {
		wxClipboard &cb = *wxTheClipboard;
		if (cb.Open()) {
			succeeded = cb.SetData(new wxTextDataObject(wxString::FromUTF8(text.c_str())));
			cb.Close();
			cb.Flush();
		}
	});
	return succeeded;
}

bool WxServices::TextExtents(AssStyle *style, std::string const& text, double& width, double& height, double& descent, double& extlead) {
	bool result = false;
	agi::dispatch::Main().Sync([&] {
		result = CalculateTextExtents(style, text, width, height, descent, extlead);
	});
	return result;
}

WxHost& WxHostFor(agi::Context *c) {
	static std::map<agi::Context *, std::unique_ptr<WxHost>> hosts;
	auto& host = hosts[c];
	if (!host) host = std::make_unique<WxHost>(c);
	return *host;
}

AssFile& WxHost::Ass() { return *c->ass; }
agi::Path& WxHost::Paths() { return *c->path; }
agi::fs::path WxHost::SubtitleFilename() const { return c->subsController->Filename(); }

AssDialogue *WxHost::ActiveLine() const { return c->selectionController->GetActiveLine(); }
std::set<AssDialogue *> const& WxHost::SelectedLines() const { return c->selectionController->GetSelectedSet(); }
void WxHost::SetSelection(std::set<AssDialogue *> selection, AssDialogue *active) {
	c->selectionController->SetSelectionAndActive(std::move(selection), active);
}
void WxHost::Commit(std::string const& description, int modification_type) {
	c->ass->Commit(to_wx(description), modification_type);
}

bool WxHost::Status(std::string const& text, int timeout_ms) {
	if (!c->frame) return false;
	auto *ctx = c;
	agi::dispatch::Main().Async([=] { ctx->frame->StatusTimeout(to_wx(text), timeout_ms); });
	return true;
}

std::optional<VideoInfo> WxHost::Video() const {
	auto *provider = c->project->VideoProvider();
	if (!provider) return std::nullopt;
	VideoInfo v;
	v.width = provider->GetWidth();
	v.height = provider->GetHeight();
	v.aspect_ratio_value = c->videoController->GetAspectRatioValue();
	v.aspect_ratio_type = static_cast<int>(c->videoController->GetAspectRatioType());
	return v;
}

bool WxHost::HasTimecodes() const { return c->project->Timecodes().IsLoaded(); }
int WxHost::FrameAtTime(int ms, agi::vfr::Time type) const { return c->videoController->FrameAtTime(ms, type); }
int WxHost::TimeAtFrame(int frame, agi::vfr::Time type) const { return c->videoController->TimeAtFrame(frame, type); }
std::vector<int> WxHost::Keyframes() const { return c->project->Keyframes(); }

std::optional<std::pair<int, int>> WxHost::AudioSelection() const {
	if (!c->audioController || !c->audioController->GetTimingController()) return std::nullopt;
	const TimeRange range = c->audioController->GetTimingController()->GetActiveLineRange();
	return std::make_pair(range.begin(), range.end());
}
}
