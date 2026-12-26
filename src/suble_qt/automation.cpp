// Automation 4 Lua for the Qt app. The code follows Aegisub's auto4_base.cpp, auto4_lua.cpp and
// auto4_lua_progresssink.cpp; see automation.h for what differs.
#include "automation.h"

#include "i18n.h"
#include "log_window.h"
#include "paths.h"
#include "progress_dialog.h"

#include "ass_dialogue.h"
#include "ass_file.h"
#include "ass_info.h"
#include "ass_style.h"
#include "auto4_lua.h"
#include "auto4_lua_api.h"
#include "options.h"

#include "suble/document.h"

#include <libaegisub/exception.h>
#include <libaegisub/format.h>
#include <libaegisub/fs.h>
#include <libaegisub/lua/modules.h>
#include <libaegisub/lua/script_reader.h>
#include <libaegisub/lua/utils.h>
#include <libaegisub/split.h>
#include <libaegisub/util.h>

#include <QApplication>
#include <QClipboard>
#include <QFileDialog>
#include <QFont>
#include <QFontMetricsF>
#include <QGuiApplication>
#include <QMessageBox>
#include <QPushButton>
#include <QSettings>
#include <QStringList>
#include <QThread>
#include <QTimer>

#include <boost/algorithm/string/classification.hpp>
#include <boost/algorithm/string/predicate.hpp>

#include <algorithm>
#include <cassert>
#include <future>
#include <mutex>
#include <tuple>
#include <typeinfo>

#ifdef _WIN32
#include <libaegisub/charset_conv_win.h>
#ifndef NOMINMAX
#define NOMINMAX   // std::max and std::clamp below
#endif
#include <windows.h>
#endif

extern "C" {
#include <lauxlib.h>
#include <lua.h>
}

using namespace agi::lua;

namespace suble_qt::automation {

namespace {

/// An Aegisub message in the interface language, ready for agi::format
std::string Tr(const char *msgid) { return T(msgid).toStdString(); }

bool OnGuiThread() { return !qApp || QThread::currentThread() == qApp->thread(); }

/// Do it on the GUI thread and wait for it: what a script asks of the window, the clipboard or the
/// fonts from the thread it runs on.
template <class F> void OnGui(F &&f) {
	if (OnGuiThread()) f();
	else QMetaObject::invokeMethod(qApp, std::forward<F>(f), Qt::BlockingQueuedConnection);
}

// ---- Messages, as wxLogError and wxLogWarning show them -----------------------------------------

std::function<void(QString const &, bool)> &MessageHandler() {
	static std::function<void(QString const &, bool)> handler;
	return handler;
}

struct PendingMessages {
	QStringList lines;
	bool error = false;
	bool scheduled = false;
};
PendingMessages &Pending() {
	static PendingMessages pending;
	return pending;
}

void Flush() {
	auto &pending = Pending();
	pending.scheduled = false;
	if (pending.lines.isEmpty()) return;
	const QString text = pending.lines.join("\n\n");
	const bool error = pending.error;
	pending.lines.clear();
	pending.error = false;
	QWidget *parent = QApplication::activeWindow();
	if (error) QMessageBox::critical(parent, T("Error"), text);
	else QMessageBox::warning(parent, T("Warning"), text);
}

/// Messages from other threads (scripts load on several at once), in the order they came, waiting
/// for the GUI thread
std::mutex &ThreadMessagesMutex() {
	static std::mutex mutex;
	return mutex;
}
std::vector<std::pair<QString, bool>> &ThreadMessages() {
	static std::vector<std::pair<QString, bool>> messages;
	return messages;
}

void Show(QString const &message, bool error) {
	Log::Add((error ? QStringLiteral("E ") : QStringLiteral("W ")) + message);
	if (auto &handler = MessageHandler()) {
		handler(message, error);
		return;
	}
	auto &pending = Pending();
	pending.lines.push_back(message);
	pending.error = pending.error || error;
	if (!pending.scheduled) {
		pending.scheduled = true;
		QTimer::singleShot(0, qApp, [] { Flush(); });
	}
}

/// Show what the other threads have said so far, before anything the GUI thread says after them
void DrainThreadMessages() {
	std::vector<std::pair<QString, bool>> messages;
	{
		std::lock_guard<std::mutex> lock(ThreadMessagesMutex());
		messages.swap(ThreadMessages());
	}
	for (auto const &[message, error] : messages) Show(message, error);
}

void Queue(QString const &message, bool error) {
	if (OnGuiThread()) {
		DrainThreadMessages();
		Show(message, error);
		return;
	}
	{
		std::lock_guard<std::mutex> lock(ThreadMessagesMutex());
		ThreadMessages().emplace_back(message, error);
	}
	QMetaObject::invokeMethod(qApp, [] { DrainThreadMessages(); }, Qt::QueuedConnection);
}

// ---- What a script can measure: Aegisub's CalculateTextExtents ----------------------------------

bool CalculateTextExtents(AssStyle *style, std::string const &text, double &width, double &height,
                          double &descent, double &extlead) {
	width = height = descent = extlead = 0;

	double fontsize = style->fontsize * 64;
	double spacing = style->spacing * 64;

#ifdef _WIN32
	// Aegisub's own code for Windows: GDI, as the renderers there measure
	auto dc = CreateCompatibleDC(nullptr);
	if (!dc) return false;

	SetMapMode(dc, MM_TEXT);

	LOGFONTW lf = {0};
	lf.lfHeight = (LONG)fontsize;
	lf.lfWeight = style->bold ? FW_BOLD : FW_NORMAL;
	lf.lfItalic = style->italic;
	lf.lfUnderline = style->underline;
	lf.lfStrikeOut = style->strikeout;
	lf.lfCharSet = style->encoding;
	lf.lfOutPrecision = OUT_TT_PRECIS;
	lf.lfClipPrecision = CLIP_DEFAULT_PRECIS;
	lf.lfQuality = ANTIALIASED_QUALITY;
	lf.lfPitchAndFamily = DEFAULT_PITCH|FF_DONTCARE;
	wcsncpy(lf.lfFaceName, agi::charset::ConvertW(style->font).c_str(), 31);

	auto font = CreateFontIndirect(&lf);
	if (!font) return false;

	auto old_font = SelectObject(dc, font);

	std::wstring wtext(agi::charset::ConvertW(text));
	if (spacing != 0 ) {
		width = 0;
		for (auto c : wtext) {
			SIZE sz;
			GetTextExtentPoint32(dc, &c, 1, &sz);
			width += sz.cx + spacing;
			height = sz.cy;
		}
	}
	else {
		SIZE sz;
		GetTextExtentPoint32(dc, &wtext[0], (int)wtext.size(), &sz);
		width = sz.cx;
		height = sz.cy;
	}

	TEXTMETRIC tm;
	GetTextMetrics(dc, &tm);
	descent = tm.tmDescent;
	extlead = tm.tmExternalLeading;

	SelectObject(dc, old_font);
	DeleteObject(font);
	DeleteObject(dc);
#else
	// Aegisub measures with a wxMemoryDC elsewhere, the toolkit's own text measuring; Qt's is the same
	// thing here. The font is asked for at 64 times its size and the result scaled back by the
	// height it came out at, as Aegisub's "semi-workaround for missing OS/2 table data" does.
	QFont thefont(QString::fromStdString(style->font));
	thefont.setPixelSize(std::max(1, static_cast<int>(fontsize)));
	thefont.setItalic(style->italic);
	thefont.setBold(style->bold);
	thefont.setUnderline(style->underline);
	thefont.setStrikeOut(style->strikeout);
	QFontMetricsF metrics(thefont);
	const QString wtext = QString::fromStdString(text);
	const double b = metrics.height();
	const double c = metrics.descent();
	const double d = metrics.leading();
	const double scaling = fontsize / (b > 0 ? b : 1);
	if (spacing) {
		for (QChar wc : wtext) {
			const double a = metrics.horizontalAdvance(wc);
			width += (a + spacing) * scaling;
			height = b > height ? b * scaling : height;
			descent = c > descent ? c * scaling : descent;
			extlead = d > extlead ? d * scaling : extlead;
		}
	}
	else {
		width = metrics.horizontalAdvance(wtext) * scaling;
		height = b * scaling;
		descent = c * scaling;
		extlead = d * scaling;
	}
#endif

	// Convert to PlayRes coordinates
	width = style->scalex / 100 * width / 64;
	height = style->scaley / 100 * height / 64;
	descent = style->scaley / 100 * descent / 64;
	extlead = style->scaley / 100 * extlead / 64;

	return true;
}

/// What a script can use when no document is involved (when it loads): Aegisub's wx services
struct AppServices final : Automation4::Services {
	void Warn(std::string const &message) override { LogWarning(QString::fromStdString(message)); }
	void Error(std::string const &message) override { LogError(QString::fromStdString(message)); }
	bool Confirm(std::string const &, std::string const &, std::string const &, std::string const &) override {
		return false;
	}
	std::string Translate(std::string const &msgid) const override { return Tr(msgid.c_str()); }
	std::string GetClipboard() override {
		std::string text;
		OnGui([&] { text = QGuiApplication::clipboard()->text().toStdString(); });
		return text;
	}
	bool SetClipboard(std::string const &text) override {
		OnGui([&] { QGuiApplication::clipboard()->setText(QString::fromStdString(text)); });
		return true;
	}
	bool TextExtents(AssStyle *style, std::string const &text, double &width, double &height,
	                 double &descent, double &extlead) override {
		bool ok = false;
		OnGui([&] { ok = CalculateTextExtents(style, text, width, height, descent, extlead); });
		return ok;
	}
};

AppServices &App() {
	static AppServices services;
	static bool installed = false;
	if (!installed) {
		installed = true;
		Automation4::SetDefaultServices(&services);
		paths::Decode(QStringLiteral("?data"));   // Aegisub's tokens, which the script paths are written with
	}
	return services;
}

/// The Lua row numbers of the selected lines: the info and style lines come first, then the events
std::vector<int> SelectedRows(DocumentHost &host) {
	auto &doc = host.Doc();
	const int offset = int(host.Ass().Info.size() + host.Ass().Styles.size());
	std::vector<int> rows;
	for (int row : doc.Selection())
		if (row >= 0 && row < doc.LineCount()) rows.push_back(offset + row + 1);
	std::sort(rows.begin(), rows.end());
	return rows;
}

int ActiveLuaRow(DocumentHost &host) {
	auto &doc = host.Doc();
	const int row = doc.ActiveRow();
	if (row < 0 || row >= doc.LineCount()) return 0;
	return int(host.Ass().Info.size() + host.Ass().Styles.size()) + row + 1;
}

/// Aegisub's "Desc|*.a;*.b|Desc 2|*.*" filter, as Qt writes it
QString QtFilter(QString const &wildcard) {
	if (wildcard.isEmpty()) return {};
	const QStringList parts = wildcard.split('|');
	QStringList filters;
	for (int i = 0; i + 1 < parts.size(); i += 2) {
		QString patterns = parts[i + 1];
		patterns.replace(';', ' ');
		filters << parts[i] + " (" + patterns + ")";
	}
	if (parts.size() % 2) filters << parts.back();
	return filters.join(";;");
}

// ---- The progress functions a running macro has (Aegisub's LuaProgressSink) ----------------------

struct RunSink {
	agi::ProgressSink *ps;
	int trace_level;
	QWidget *window;
};

RunSink *GetSink(lua_State *L, int idx) {
	assert(lua_type(L, idx) == LUA_TUSERDATA);
	return *static_cast<RunSink **>(lua_touserdata(L, idx));
}

int LuaSetProgress(lua_State *L) {
	GetSink(L, lua_upvalueindex(1))->ps->SetProgress(lua_tonumber(L, 1), 100);
	return 0;
}

int LuaSetTask(lua_State *L) {
	GetSink(L, lua_upvalueindex(1))->ps->SetMessage(check_string(L, 1));
	return 0;
}

int LuaSetTitle(lua_State *L) {
	GetSink(L, lua_upvalueindex(1))->ps->SetTitle(check_string(L, 1));
	return 0;
}

int LuaGetCancelled(lua_State *L) {
	lua_pushboolean(L, GetSink(L, lua_upvalueindex(1))->ps->IsCancelled());
	return 1;
}

int LuaDebugOut(lua_State *L) {
	RunSink *sink = GetSink(L, lua_upvalueindex(1));

	// Check trace level
	if (lua_type(L, 1) == LUA_TNUMBER) {
		if (lua_tointeger(L, 1) > sink->trace_level)
			return 0;
		// remove trace level
		lua_remove(L, 1);
	}

	// Only do format-string handling if there's more than one argument left
	// (If there's more than one argument left, assume first is a format string and rest are format arguments)
	if (lua_gettop(L) > 1) {
		// Format the string
		lua_getglobal(L, "string");
		lua_getfield(L, -1, "format");
		// Here stack contains format string, format arguments, 'string' table, format function
		// remove 'string' table
		lua_remove(L, -2);
		// put the format function into place
		lua_insert(L, 1);
		// call format function
		if (lua_pcall(L, lua_gettop(L) - 1, 1, 0)) {
			// format failed so top of the stack now has an error message
			// which we want to add position information to
			luaL_where(L, 1);
			lua_insert(L, 1);
			lua_concat(L, 2);
			throw error_tag{};
		}
	}

	// Top of stack is now a string to output
	sink->ps->Log(check_string(L, 1));
	return 0;
}

int LuaDisplayOpenDialog(lua_State *L) {
	RunSink *sink = GetSink(L, lua_upvalueindex(1));
	const QString message = QString::fromStdString(check_string(L, 1));
	const QString dir = QString::fromStdString(check_string(L, 2));
	const QString file = QString::fromStdString(check_string(L, 3));
	const QString wildcard = QString::fromStdString(check_string(L, 4));
	const bool multiple = !!lua_toboolean(L, 5);
	const bool must_exist = lua_toboolean(L, 6) || lua_isnil(L, 6);

	QStringList picked;
	bool cancelled = true;
	OnGui([&] {
		QFileDialog diag(sink->window, message, dir, QtFilter(wildcard));
		diag.setAcceptMode(QFileDialog::AcceptOpen);
		diag.setFileMode(multiple ? QFileDialog::ExistingFiles
		                          : must_exist ? QFileDialog::ExistingFile : QFileDialog::AnyFile);
		if (!file.isEmpty()) diag.selectFile(file);
		if (diag.exec() == QDialog::Accepted) {
			cancelled = false;
			for (QString const &path : diag.selectedFiles()) picked << QDir::toNativeSeparators(path);
		}
	});

	if (cancelled) {
		lua_pushnil(L);
	} else if (multiple) {
		lua_createtable(L, picked.size(), 0);
		for (int i = 0; i < picked.size(); ++i) {
			lua_pushstring(L, picked[i].toUtf8().constData());
			lua_rawseti(L, -2, i + 1);
		}
	} else {
		lua_pushstring(L, picked.value(0).toUtf8().constData());
	}
	return 1;
}

int LuaDisplaySaveDialog(lua_State *L) {
	RunSink *sink = GetSink(L, lua_upvalueindex(1));
	const QString message = QString::fromStdString(check_string(L, 1));
	const QString dir = QString::fromStdString(check_string(L, 2));
	const QString file = QString::fromStdString(check_string(L, 3));
	const QString wildcard = QString::fromStdString(check_string(L, 4));
	const bool prompt_overwrite = !lua_toboolean(L, 5);

	QString picked;
	bool cancelled = true;
	OnGui([&] {
		QFileDialog diag(sink->window, message, dir, QtFilter(wildcard));
		diag.setAcceptMode(QFileDialog::AcceptSave);
		diag.setFileMode(QFileDialog::AnyFile);
		if (!prompt_overwrite) diag.setOption(QFileDialog::DontConfirmOverwrite);
		if (!file.isEmpty()) diag.selectFile(file);
		if (diag.exec() == QDialog::Accepted && !diag.selectedFiles().isEmpty()) {
			cancelled = false;
			picked = QDir::toNativeSeparators(diag.selectedFiles().front());
		}
	});

	if (cancelled) lua_pushnil(L);
	else lua_pushstring(L, picked.toUtf8().constData());
	return 1;
}

template <lua_CFunction fn>
void set_field_to_closure(lua_State *L, const char *name, int ps_idx = -3) {
	lua_pushvalue(L, ps_idx);
	lua_pushcclosure(L, exception_wrapper<fn>, 1);
	lua_setfield(L, -2, name);
}

void set_field_to_nil(lua_State *L, int idx, const char *name) {
	lua_pushnil(L);
	lua_setfield(L, idx, name);
}

/// Puts aegisub.progress, aegisub.debug, aegisub.log and aegisub.dialog in place for one run, and
/// takes them away again afterwards, as Aegisub's LuaProgressSink does.
class LuaProgressSink {
	lua_State *L;
	RunSink sink_;

public:
	LuaProgressSink(lua_State *L, agi::ProgressSink *ps, QWidget *window, bool allow_config_dialog)
	: L(L), sink_{ps, TraceLevel(), window} {
		auto ud = static_cast<RunSink **>(lua_newuserdata(L, sizeof(RunSink *)));
		*ud = &sink_;

		// register progress reporting stuff
		lua_getglobal(L, "aegisub");

		// Create aegisub.progress table
		lua_createtable(L, 0, 5);
		set_field_to_closure<LuaSetProgress>(L, "set");
		set_field_to_closure<LuaSetTask>(L, "task");
		set_field_to_closure<LuaSetTitle>(L, "title");
		set_field_to_closure<LuaGetCancelled>(L, "is_cancelled");
		lua_setfield(L, -2, "progress");

		// Create aegisub.debug table
		lua_createtable(L, 0, 4);
		set_field_to_closure<LuaDebugOut>(L, "out");
		lua_setfield(L, -2, "debug");

		// Set aegisub.log
		set_field_to_closure<LuaDebugOut>(L, "log", -2);

		if (allow_config_dialog) {
			// aegisub.dialog.display comes with the script dialogs
			lua_createtable(L, 0, 3);
			set_field_to_closure<LuaDisplayOpenDialog>(L, "open");
			set_field_to_closure<LuaDisplaySaveDialog>(L, "save");
			lua_setfield(L, -2, "dialog");
		}

		// reference so other objects can also find the progress sink
		lua_pushvalue(L, -2);
		lua_setfield(L, LUA_REGISTRYINDEX, "progress_sink");

		lua_pop(L, 2);
	}

	~LuaProgressSink() {
		// remove progress reporting stuff
		lua_getglobal(L, "aegisub");
		set_field_to_nil(L, -2, "progress");
		set_field_to_nil(L, -2, "debug");
		lua_pop(L, 1);

		set_field_to_nil(L, LUA_REGISTRYINDEX, "progress_sink");
	}
};

/// Run a lua function on a background thread (Aegisub's LuaThreadedCall)
/// @throws agi::UserCancelException if the function fails to run to completion (either due to cancelling or errors)
void LuaThreadedCall(lua_State *L, int nargs, int nresults, QString const &title, QWidget *parent, bool can_open_config) {
	bool failed = false;
	try {
		RunInBackground(parent, title, [&](agi::ProgressSink *ps, QWidget *window) {
			LuaProgressSink lps(L, ps, window, can_open_config);

			// Insert our error handler under the function to call
			lua_pushcclosure(L, add_stack_trace, 0);
			lua_insert(L, -nargs - 2);

			if (lua_pcall(L, nargs, nresults, -nargs - 2)) {
				if (!lua_isnil(L, -1)) {
					// if the call failed, log the error here
					ps->Log("\n\nLua reported a runtime error:\n");
					ps->Log(get_string_or_default(L, -1));
				}
				lua_pop(L, 2);
				failed = true;
			}
			else
				lua_remove(L, -nresults - 1);

			lua_gc(L, LUA_GCCOLLECT, 0);
		});
	} catch (agi::UserCancelException const &) {
		// The progress window was cancelled after the function ran through: its return values are
		// still on the stack, and the caller expects none
		if (!failed)
			lua_pop(L, nresults);
		throw;
	}
	if (failed)
		throw agi::UserCancelException("Script threw an error");
}

std::function<void(QWidget *)> &ProgressObserver() {
	static std::function<void(QWidget *)> observer;
	return observer;
}

}

// ---- Options -------------------------------------------------------------------------------------

QString AutoloadPath() {
	return QSettings().value("path/automation/autoload", QStringLiteral("?user/automation/autoload/|?data/automation/autoload/")).toString();
}
QString IncludePath() {
	return QSettings().value("path/automation/include", QStringLiteral("?user/automation/include/|?data/automation/include/")).toString();
}
QString BasePath() {
	return QSettings().value("path/automation/base", QStringLiteral("?data/automation/")).toString();
}
int TraceLevel() { return QSettings().value("automation/trace_level", 3).toInt(); }

void LogError(QString const &message) { Queue(message, true); }
void LogWarning(QString const &message) { Queue(message, false); }
void SetMessageHandler(std::function<void(QString const &, bool)> handler) { MessageHandler() = std::move(handler); }

void SetProgressWindowObserver(std::function<void(QWidget *)> observer) { ProgressObserver() = std::move(observer); }

void RunInBackground(QWidget *parent, QString const &title, std::function<void(agi::ProgressSink *, QWidget *)> task) {
	ProgressDialog dialog(parent, title);
	if (auto &observer = ProgressObserver()) QTimer::singleShot(0, &dialog, [&dialog, &observer] { observer(&dialog); });
	dialog.Run([&](agi::ProgressSink *ps) { task(ps, &dialog); });
}

// ---- DocumentHost --------------------------------------------------------------------------------

DocumentHost::DocumentHost(suble::Document &doc, Hooks hooks)
: doc_(doc), hooks_(std::move(hooks)) {
	App();
	ReadSelection();
}

// The script stays as it is while a macro runs: LuaAssFile changes its own copy of the line list and
// writes it back in ProcessingComplete, on the GUI thread, which marks the rows as changed first.
AssFile &DocumentHost::Ass() { return const_cast<AssFile &>(doc_.Ass()); }

agi::Path &DocumentHost::Paths() {
	// Aegisub's context path: the program's tokens, and ?script for the subtitles' own folder
	if (config::path) paths_ = *config::path;
	const agi::fs::path file = SubtitleFilename();
	if (!file.empty()) paths_.SetToken("?script", file.parent_path());
	return paths_;
}

agi::fs::path DocumentHost::SubtitleFilename() const {
	if (!hooks_.filename) return {};
	const QString file = hooks_.filename();
	return file.isEmpty() ? agi::fs::path() : agi::fs::path(file.toStdString());
}

AssDialogue *DocumentHost::ActiveLine() const { return active_; }
std::set<AssDialogue *> const &DocumentHost::SelectedLines() const { return selection_; }

void DocumentHost::ReadSelection() {
	selection_.clear();
	for (int row : doc_.Selection())
		if (AssDialogue *line = doc_.Line(row)) selection_.insert(line);
	active_ = doc_.ActiveRow() >= 0 ? doc_.Line(doc_.ActiveRow()) : nullptr;
}

void DocumentHost::SetSelection(std::set<AssDialogue *> selection, AssDialogue *active) {
	std::vector<int> rows;
	for (AssDialogue *line : selection) {
		const int row = doc_.RowOf(line);
		if (row >= 0) rows.push_back(row);
	}
	std::sort(rows.begin(), rows.end());
	int active_row = active ? doc_.RowOf(active) : -1;
	if (active_row < 0 && !rows.empty()) active_row = rows.front();
	doc_.SetSelection(std::move(rows), active_row);
	ReadSelection();
}

void DocumentHost::Commit(std::string const &description, int) {
	doc_.Edit();   // the lines were replaced: the document's row list is out of date
	doc_.Commit(description);
}

bool DocumentHost::Status(std::string const &text, int timeout_ms) {
	if (!hooks_.status) return false;
	const QString message = QString::fromStdString(text);
	auto status = hooks_.status;
	OnGui([&] { status(message, timeout_ms); });
	return true;
}

void DocumentHost::Warn(std::string const &message) { App().Warn(message); }
void DocumentHost::Error(std::string const &message) { App().Error(message); }
bool DocumentHost::Confirm(std::string const &a, std::string const &b, std::string const &c, std::string const &d) {
	return App().Confirm(a, b, c, d);
}
std::string DocumentHost::Translate(std::string const &msgid) const { return Tr(msgid.c_str()); }
std::string DocumentHost::GetClipboard() { return App().GetClipboard(); }
bool DocumentHost::SetClipboard(std::string const &text) { return App().SetClipboard(text); }
bool DocumentHost::TextExtents(AssStyle *style, std::string const &text, double &width, double &height,
                               double &descent, double &extlead) {
	return App().TextExtents(style, text, width, height, descent, extlead);
}

// ---- Macro (Aegisub's LuaCommand) ----------------------------------------------------------------

int Macro::LuaRegister(lua_State *L) {
	static std::mutex mutex;
	Script *script = Script::GetScriptObject(L);
	auto macro = std::make_unique<Macro>(L, script);
	std::lock_guard<std::mutex> lock(mutex);
	script->RegisterMacro(std::move(macro));
	return 0;
}

Macro::Macro(lua_State *L, Script *script)
: L(L)
, script_(script)
, display_(QString::fromStdString(check_string(L, 1)))
, help_(QString::fromUtf8(lua_tostring(L, 2))) {
	lua_getfield(L, LUA_REGISTRYINDEX, "filename");
	cmd_name_ = agi::format("automation/lua/%s/%s", check_string(L, -1), check_string(L, 1));
	lua_pop(L, 1);

	if (!lua_isfunction(L, 3))
		error(L, "The macro processing function must be a function");

	has_validate_ = lua_isfunction(L, 4);
	has_isactive_ = lua_isfunction(L, 5);

	// new table for containing the functions for this feature
	lua_createtable(L, 0, 3);

	// store processing function
	push_value(L, "run");
	lua_pushvalue(L, 3);
	lua_rawset(L, -3);

	// store validation function
	push_value(L, "validate");
	lua_pushvalue(L, 4);
	lua_rawset(L, -3);

	// store active function
	push_value(L, "isactive");
	lua_pushvalue(L, 5);
	lua_rawset(L, -3);

	// store the table in the registry
	ref_ = luaL_ref(L, LUA_REGISTRYINDEX);
}

Macro::~Macro() { luaL_unref(L, LUA_REGISTRYINDEX, ref_); }

void Macro::PushFunction(const char *function) const {
	// get this feature's function pointers
	lua_rawgeti(L, LUA_REGISTRYINDEX, ref_);
	push_value(L, function);
	lua_rawget(L, -2);
	// remove the function table
	lua_remove(L, -2);
	assert(lua_isfunction(L, -1));
}

bool Macro::Validate(DocumentHost &host) {
	if (!has_validate_) return true;

	host.ReadSelection();
	Automation4::SetHost(L, &host);

	// Error handler goes under the function to call
	lua_pushcclosure(L, add_stack_trace, 0);

	PushFunction("validate");
	auto subsobj = new Automation4::LuaAssFile(L, &host.Ass());

	push_value(L, SelectedRows(host));
	if (int active = ActiveLuaRow(host))
		push_value(L, active);
	else
		lua_pushnil(L);

	int err = lua_pcall(L, 3, 2, -5 /* three args, function, error handler */);
	subsobj->ProcessingComplete();

	if (err) {
		host.Warn(agi::format(Tr("Runtime error in Lua macro validation function:\n%s").c_str(), get_string_or_default(L, -1)));
		lua_pop(L, 2);
		return false;
	}

	bool result = !!lua_toboolean(L, -2);

	const QString new_help_string = QString::fromUtf8(lua_tostring(L, -1));
	if (!new_help_string.isEmpty())
		help_ = new_help_string;

	lua_pop(L, 3); // two return values and error handler

	return result;
}

void Macro::Run(DocumentHost &host) {
	LuaStackcheck stackcheck(L);
	host.ReadSelection();
	Automation4::SetHost(L, &host);
	stackcheck.check_stack(0);

	PushFunction("run");
	auto subsobj = new Automation4::LuaAssFile(L, &host.Ass(), true, true, [&host](std::string const &desc, int type) {
		host.Commit(desc, type);
	});

	int original_offset = int(host.Ass().Info.size() + host.Ass().Styles.size()) + 1;
	auto original_sel = SelectedRows(host);
	int original_active = ActiveLuaRow(host);

	push_value(L, original_sel);
	push_value(L, original_active);

	try {
		LuaThreadedCall(L, 3, 2, display_, host.Window(), true);
	}
	catch (agi::UserCancelException const &) {
		subsobj->Cancel();
		stackcheck.check_stack(0);
		return;
	}

	host.Doc().Edit();   // the lines may be replaced from here on
	auto lines = subsobj->ProcessingComplete(display_.toStdString());

	AssDialogue *active_line = nullptr;
	int active_idx = original_active;

	// Check for a new active row
	if (lua_isnumber(L, -1)) {
		active_idx = lua_tointeger(L, -1);
		if (active_idx < 1 || active_idx > (int)lines.size()) {
			host.Error(agi::format(Tr("Active row %d is out of bounds (must be 1-%u)").c_str(), active_idx, lines.size()));
			active_idx = original_active;
		}
	}

	stackcheck.check_stack(2);
	lua_pop(L, 1);

	// top of stack will be selected lines array, if any was returned
	if (lua_istable(L, -1)) {
		std::set<AssDialogue *> sel;
		lua_for_each(L, [&] {
			if (!lua_isnumber(L, -1))
				return;
			int cur = lua_tointeger(L, -1);
			if (cur < 1 || cur > (int)lines.size()) {
				host.Error(agi::format(Tr("Selected row %d is out of bounds (must be 1-%u)").c_str(), cur, lines.size()));
				throw LuaForEachBreak();
			}

			AssEntry *curline = lines[cur - 1];
			if (typeid(*curline) != typeid(AssDialogue)) {
				host.Error(agi::format(Tr("Selected row %d is not a dialogue line").c_str(), cur));
				throw LuaForEachBreak();
			}

			auto diag = static_cast<AssDialogue *>(curline);
			sel.insert(diag);
			if (!active_line || active_idx == cur)
				active_line = diag;
		});

		AssDialogue *new_active = host.ActiveLine();
		if (active_line && (active_idx > 0 || !sel.count(new_active)))
			new_active = active_line;
		if (sel.empty() && new_active)
			sel.insert(new_active);
		host.SetSelection(std::move(sel), new_active);
	}
	else {
		lua_pop(L, 1);

		std::set<AssDialogue *> new_sel;
		AssDialogue *new_active = nullptr;

		int prev = original_offset;
		auto it = host.Ass().Events.begin();
		for (int row : original_sel) {
			while (row > prev && it != host.Ass().Events.end()) {
				++prev;
				++it;
			}
			if (it == host.Ass().Events.end()) break;
			new_sel.insert(&*it);
			if (row == original_active)
				new_active = &*it;
		}

		if (new_sel.empty() && !host.Ass().Events.empty())
			new_sel.insert(&host.Ass().Events.front());
		if (!new_sel.empty() && !new_sel.count(new_active))
			new_active = *new_sel.begin();
		host.SetSelection(std::move(new_sel), new_active);
	}

	stackcheck.check_stack(0);
}

bool Macro::IsActive(DocumentHost &host) {
	if (!has_isactive_) return false;

	LuaStackcheck stackcheck(L);

	host.ReadSelection();
	Automation4::SetHost(L, &host);
	stackcheck.check_stack(0);

	PushFunction("isactive");
	auto subsobj = new Automation4::LuaAssFile(L, &host.Ass());
	push_value(L, SelectedRows(host));
	if (int active = ActiveLuaRow(host))
		push_value(L, active);
	else
		lua_pushnil(L);

	int err = lua_pcall(L, 3, 1, 0);
	subsobj->ProcessingComplete();

	bool result = false;
	if (err)
		host.Warn(agi::format(Tr("Runtime error in Lua macro IsActive function:\n%s").c_str(), get_string_or_default(L, -1)));
	else
		result = !!lua_toboolean(L, -1);

	// clean up stack (result or error message)
	stackcheck.check_stack(1);
	lua_pop(L, 1);

	return result;
}

// ---- Export filters, registered now and listed ---------------------------------------------------

namespace {
int LuaRegisterFilter(lua_State *L) {
	ExportFilterInfo filter;
	filter.name = check_string(L, 1);
	filter.description = get_string_or_default(L, 2);
	filter.priority = lua_tointeger(L, 3);

	if (!lua_isfunction(L, 4))
		error(L, "The filter processing function must be a function");

	// new table for containing the functions for this feature
	lua_createtable(L, 0, 2);

	// store processing function
	push_value(L, "run");
	lua_pushvalue(L, 4);
	lua_rawset(L, -3);

	// store config function
	push_value(L, "config");
	lua_pushvalue(L, 5);
	filter.has_config = lua_isfunction(L, -1);
	lua_rawset(L, -3);

	// store the table in the registry
	filter.ref = luaL_ref(L, LUA_REGISTRYINDEX);

	Script::GetScriptObject(L)->RegisterFilter(std::move(filter));
	return 0;
}
}

// ---- Script (Aegisub's LuaScript) ----------------------------------------------------------------

Script::Script(agi::fs::path filename)
: filename_(std::move(filename)) {
	App();
	include_path_.emplace_back(filename_.parent_path());

	std::string include_paths = IncludePath().toStdString();
	for (auto tok : agi::Split(include_paths, '|')) {
		auto path = config::path->Decode(std::string(tok));
		if (path.is_absolute() && agi::fs::DirectoryExists(path))
			include_path_.emplace_back(std::move(path));
	}
	Create();
}

Script::~Script() { Destroy(); }

std::vector<Macro *> Script::GetMacros() const {
	std::vector<Macro *> ret;
	for (auto const &macro : macros_) ret.push_back(macro.get());
	return ret;
}

void Script::RegisterMacro(std::unique_ptr<Macro> macro) {
	for (auto const &existing : macros_) {
		if (existing->Name() == macro->Name()) {
			error(L, "A macro named '%s' is already defined in script '%s'",
			      macro->Display().toUtf8().constData(), name_.c_str());
		}
	}
	macros_.push_back(std::move(macro));
}

Script *Script::GetScriptObject(lua_State *L) {
	lua_getfield(L, LUA_REGISTRYINDEX, "aegisub");
	void *ptr = lua_touserdata(L, -1);
	lua_pop(L, 1);
	return static_cast<Script *>(ptr);
}

void Script::Create() {
	Destroy();

	name_ = GetPrettyFilename().string();
	description_.clear();
	author_.clear();
	version_.clear();
	warnings_.clear();

	// create lua environment
	L = luaL_newstate();
	if (!L) {
		description_ = Tr("Could not initialize Lua state");
		return;
	}

	bool loaded = false;
	struct Guard {
		Script *self;
		bool &loaded;
		~Guard() { if (!loaded) self->Destroy(); }
	} guard{this, loaded};
	LuaStackcheck stackcheck(L);

	// register standard libs
	preload_modules(L);
	stackcheck.check_stack(0);

	// dofile and loadfile are replaced with include
	lua_pushnil(L);
	lua_setglobal(L, "dofile");
	lua_pushnil(L);
	lua_setglobal(L, "loadfile");
	push_value(L, exception_wrapper<LuaInclude>);
	lua_setglobal(L, "include");

	// Replace the default lua module loader with our unicode compatible
	// one and set the module search path
	if (!Install(L, include_path_, config::path->Decode("?data/automation/include/"), config::path->Decode("?cache/auto4cache"))) {
		description_ = get_string_or_default(L, 1);
		lua_pop(L, 1);
		return;
	}
	stackcheck.check_stack(0);

	// prepare stuff in the registry

	// store the script's filename
	push_value(L, GetFilename().stem());
	lua_setfield(L, LUA_REGISTRYINDEX, "filename");
	stackcheck.check_stack(0);

	// reference to the script object
	push_value(L, static_cast<void *>(this));
	lua_setfield(L, LUA_REGISTRYINDEX, "aegisub");
	stackcheck.check_stack(0);

	// make "aegisub" table
	lua_pushstring(L, "aegisub");
	lua_createtable(L, 0, 14);

	set_field<Macro::LuaRegister>(L, "register_macro");
	set_field<LuaRegisterFilter>(L, "register_filter");
	Automation4::FillApi(L);

	// store aegisub table to globals
	lua_settable(L, LUA_GLOBALSINDEX);
	stackcheck.check_stack(0);

	// load user script
	if (!LoadFile(L, GetFilename())) {
		description_ = get_string_or_default(L, 1);
		lua_pop(L, 1);
		return;
	}
	stackcheck.check_stack(1);

	// Insert our error handler under the user's script
	lua_pushcclosure(L, add_stack_trace, 0);
	lua_insert(L, -2);

	// and execute it
	// this is where features are registered
	if (lua_pcall(L, 0, 0, -2)) {
		// error occurred, assumed to be on top of Lua stack
		description_ = agi::format(Tr("Error initialising Lua script \"%s\":\n\n%s").c_str(), GetPrettyFilename().string(), get_string_or_default(L, -1));
		lua_pop(L, 2); // error + error handler
		return;
	}
	lua_pop(L, 1); // error handler
	stackcheck.check_stack(0);

	lua_getglobal(L, "version");
	if (lua_isnumber(L, -1) && lua_tointeger(L, -1) == 3) {
		lua_pop(L, 1); // just to avoid tripping the stackcheck in debug
		description_ = Tr("Attempted to load an Automation 3 script as an Automation 4 Lua script. Automation 3 is no longer supported.");
		stackcheck.check_stack(0);
		return;
	}

	name_ = get_global_string(L, "script_name");
	description_ = get_global_string(L, "script_description");
	author_ = get_global_string(L, "script_author");
	version_ = get_global_string(L, "script_version");

	if (name_.empty())
		name_ = GetPrettyFilename().string();

	lua_pop(L, 1);
	stackcheck.check_stack(0);

	lua_getfield(L, LUA_REGISTRYINDEX, "warnings");
	if (!lua_isnil(L, -1)) {
		lua_for_each(L, [this] {
			this->warnings_.push_back(check_string(L, -1));
		});
	} else {
		lua_pop(L, 1);
	}
	lua_getfield(L, LUA_GLOBALSINDEX, "aegisub");
	Automation4::SetPostloadWarning(L);
	lua_pop(L, 1);

	stackcheck.check_stack(0);

	// if we got this far, the script should be ready
	loaded = true;
}

void Script::Destroy() {
	// Assume the script object is clean if there's no Lua state
	if (!L) return;

	macros_.clear();
	for (auto const &filter : filters_) luaL_unref(L, LUA_REGISTRYINDEX, filter.ref);
	filters_.clear();

	lua_close(L);
	L = nullptr;
}

int Script::LuaInclude(lua_State *L) {
	const Script *s = GetScriptObject(L);

	const std::string filename(check_string(L, 1));
	agi::fs::path filepath;

	// Relative or absolute path
	if (!boost::all(filename, !boost::is_any_of("/\\")))
		filepath = s->GetFilename().parent_path() / filename;
	else { // Plain filename
		for (auto const &dir : s->include_path_) {
			filepath = dir / filename;
			if (agi::fs::FileExists(filepath))
				break;
		}
	}

	if (!agi::fs::FileExists(filepath))
		return error(L, "Lua include not found: %s", filename.c_str());

	if (!LoadFile(L, filepath))
		return error(L, "Error loading Lua include \"%s\":\n%s", filename.c_str(), check_string(L, -1).c_str());

	int pretop = lua_gettop(L) - 1; // don't count the function value itself

	if (lua_pcall(L, 0, LUA_MULTRET, 0))
		return error(L, "Error running Lua include \"%s\":\n%s", filename.c_str(), check_string(L, -1).c_str());

	return lua_gettop(L) - pretop;
}

// ---- ScriptFactory -------------------------------------------------------------------------------

std::unique_ptr<Script> CreateFromFile(agi::fs::path const &filename, bool complain_about_unrecognised) {
	if (agi::fs::HasExtension(filename, "lua") || agi::fs::HasExtension(filename, "moon")) {
		auto s = std::make_unique<Script>(filename);
		if (!s->GetLoadedState())
			LogError(Tf("Failed to load Automation script '%s':\n%s", filename.string(), s->GetDescription()));
		for (auto const &warning : s->GetWarnings())
			LogWarning(Tf("Warning when loading Automation script '%s':\n%s", filename.string(), warning));
		return s;
	}

	if (complain_about_unrecognised)
		LogError(Tf("The file was not recognised as an Automation script: %s", filename.string()));
	return nullptr;
}

QString WildcardString() {
	// Aegisub's "Lua scripts (*.lua,*.moon)|*.lua;*.moon|All Files (*.*)|*.*", written for Qt
	return QStringLiteral("Lua scripts (*.lua *.moon);;") + T("All Files") + " (*.*)";
}

// ---- ScriptManager -------------------------------------------------------------------------------

void ScriptManager::Add(std::unique_ptr<Script> script) {
	if (!script) return;
	scripts_.emplace_back(std::move(script));
	ScriptsChanged();
}

void ScriptManager::Remove(Script *script) {
	auto i = std::find_if(scripts_.begin(), scripts_.end(), [&](std::unique_ptr<Script> const &s) { return s.get() == script; });
	if (i != scripts_.end())
		scripts_.erase(i);
	ScriptsChanged();
}

void ScriptManager::RemoveAll() {
	scripts_.clear();
	ScriptsChanged();
}

void ScriptManager::Reload(Script *script) {
	script->Reload();
	ScriptsChanged();
}

std::vector<Macro *> ScriptManager::GetMacros() const {
	std::vector<Macro *> macros;
	for (auto const &script : scripts_) {
		auto sfs = script->GetMacros();
		macros.insert(macros.end(), sfs.begin(), sfs.end());
	}
	return macros;
}

int ScriptManager::AddScriptChangeListener(std::function<void()> listener) {
	listeners_.emplace_back(next_listener_, std::move(listener));
	return next_listener_++;
}

void ScriptManager::RemoveScriptChangeListener(int id) {
	listeners_.erase(std::remove_if(listeners_.begin(), listeners_.end(), [id](auto const &l) { return l.first == id; }),
	                 listeners_.end());
}

void ScriptManager::ScriptsChanged() {
	auto listeners = listeners_;
	for (auto const &listener : listeners) listener.second();
}

// ---- AutoloadScriptManager -----------------------------------------------------------------------

AutoloadScriptManager::AutoloadScriptManager(QString path)
: path_(std::move(path)) {
	Reload();
}

void AutoloadScriptManager::Reload() {
	scripts_.clear();

	std::vector<std::future<std::unique_ptr<Script>>> script_futures;

	std::set<agi::fs::path> dirnames;
	const std::string path = path_.toStdString();
	for (auto tok : agi::Split(path, '|')) {
		auto dirname = config::path->Decode(std::string(tok));
		if (!agi::fs::DirectoryExists(dirname)) continue;

		if (dirnames.count(dirname)) continue;
		dirnames.insert(dirname);

		for (auto filename : agi::fs::DirectoryIterator(dirname, "*.*"))
			script_futures.emplace_back(std::async(std::launch::async, [=] {
				return CreateFromFile(dirname / filename, false);
			}));
	}

	int error_count = 0;
	int warning_count = 0;   // Count of scripts that have warnings (as opposed to count of all warnings)
	for (auto &future : script_futures) {
		auto s = future.get();
		if (s) {
			if (!s->GetLoadedState()) ++error_count;
			if (!s->GetWarnings().empty()) ++warning_count;
			scripts_.emplace_back(std::move(s));
		}
	}
	DrainThreadMessages();   // each script's own errors, then what is said about them all

	if (error_count == 1) {
		LogWarning(T("A script in the Automation autoload directory failed to load.\nPlease review the errors, fix them and use the Rescan Autoload Dir button in Automation Manager to load the scripts again."));
	}
	else if (error_count > 1) {
		LogWarning(T("Multiple scripts in the Automation autoload directory failed to load.\nPlease review the errors, fix them and use the Rescan Autoload Dir button in Automation Manager to load the scripts again."));
	}
	else if (warning_count == 1) {
		LogWarning(T("A script in the Automation autoload directory loaded with warnings.\nPlease review the warnings, fix them and use the Rescan Autoload Dir button in Automation Manager to load the scripts again."));
	}
	else if (warning_count > 1) {
		LogWarning(T("Multiple scripts in the Automation autoload directory loaded with warnings.\nPlease review the warnings, fix them and use the Rescan Autoload Dir button in Automation Manager to load the scripts again."));
	}

	ScriptsChanged();
}

AutoloadScriptManager &GlobalScripts() {
	static std::unique_ptr<AutoloadScriptManager> global;
	App();
	if (!global) global = std::make_unique<AutoloadScriptManager>(AutoloadPath());
	return *global;
}

// ---- LocalScriptManager --------------------------------------------------------------------------

LocalScriptManager::LocalScriptManager(suble::Document &doc, std::function<QString()> filename, QWidget *window)
: doc_(doc), filename_(std::move(filename)), window_(window) {
	App();
	AddScriptChangeListener([this] { SaveLoadedList(); });
}

void LocalScriptManager::Reload() {
	bool was_empty = scripts_.empty();
	scripts_.clear();

	auto const &local_scripts = doc_.Ass().Properties.automation_scripts;

	using PathTuple = std::tuple<std::string, agi::fs::path, agi::fs::path>;
	std::vector<PathTuple> resolvedpaths;

	// Aegisub uses the option as it is written, tokens and all; decoded, "$" names can be found
	auto autobasefn = config::path->Decode(BasePath().toStdString());
	const QString subtitles = filename_ ? filename_() : QString();

	for (auto tok : agi::Split(local_scripts, '|')) {
		tok = agi::Trim(tok);
		if (tok.size() == 0) continue;
		char first_char = tok[0];
		std::string trimmed(begin(tok) + 1, end(tok));

		agi::fs::path basepath;
		if (first_char == '~') {
			basepath = agi::fs::path(subtitles.toStdString()).parent_path();
		} else if (first_char == '$') {
			basepath = autobasefn;
		} else if (first_char == '/') {
		} else {
			LogWarning(Tf("Automation Script referenced with unknown location specifier character.\nLocation specifier found: %c\nFilename specified: %s",
			              first_char, trimmed));
			continue;
		}
		auto sfname = basepath / trimmed;
		resolvedpaths.emplace_back(std::string(tok), basepath, sfname);
	}

	if (resolvedpaths.empty()) {
		if (!was_empty)
			ScriptsChanged();
		return;
	}

	QStringList listing;
	for (auto const &paths : resolvedpaths)
		listing << Tf("    %s (%s)", std::get<0>(paths), std::get<2>(paths).string());

	bool trust = false;
	if (ask_trust) {
		trust = ask_trust(listing.join("\n"));
	} else {
		QMessageBox dlg(QMessageBox::Warning, T("Load associated automation scripts?"),
			T("The subtitle file you have opened contains local automation scripts. "
			  "Do you want to load the associated automation scripts?\n"
			  "\n"
			  "List of scripts:\n\n%s\n\n"
			  "You should only load associated automation scripts if you trust their authors! "
			  "They are not required to view or edit the subtitle file.").replace("%s", listing.join("\n")),
			QMessageBox::Ok | QMessageBox::Cancel, window_);
		dlg.button(QMessageBox::Ok)->setText(T("Trust the authors && load scripts"));
		dlg.button(QMessageBox::Cancel)->setText(T("No"));
		dlg.setDefaultButton(QMessageBox::Cancel);
		trust = dlg.exec() == QMessageBox::Ok;
	}
	if (!trust) {
		if (!was_empty)
			ScriptsChanged();
		else
			SaveLoadedList();
		return;
	}

	for (auto const &[tok, basepath, sfname] : resolvedpaths) {
		if (agi::fs::FileExists(sfname))
			scripts_.emplace_back(CreateFromFile(sfname, true));
		else {
			LogWarning(Tf("Automation Script referenced could not be found.\nFilename specified: %s\nSearched relative to: %s\nResolved filename: %s",
			              tok, basepath.string(), sfname.string()));
		}
	}

	scripts_.erase(std::remove(scripts_.begin(), scripts_.end(), nullptr), scripts_.end());
	ScriptsChanged();
}

void LocalScriptManager::SaveLoadedList() {
	// Store Automation script data
	// Re-build the automation-scripts list
	std::string scripts_string;
	agi::fs::path autobasefn = config::path->Decode(BasePath().toStdString());

	agi::Path paths;
	if (config::path) paths = *config::path;
	const QString subtitles = filename_ ? filename_() : QString();
	if (!subtitles.isEmpty()) paths.SetToken("?script", agi::fs::path(subtitles.toStdString()).parent_path());

	for (auto const &script : GetScripts()) {
		if (!scripts_string.empty())
			scripts_string += "|";

		auto scriptfn(script->GetFilename().string());
		auto autobase_rel = paths.MakeRelative(scriptfn, autobasefn);
		auto assfile_rel = paths.MakeRelative(scriptfn, std::string_view("?script"));

		if (autobase_rel.string().size() <= scriptfn.size() && autobase_rel.string().size() <= assfile_rel.string().size()) {
			scriptfn = "$" + autobase_rel.generic_string();
		} else if (assfile_rel.string().size() <= scriptfn.size() && assfile_rel.string().size() <= autobase_rel.string().size()) {
			scriptfn = "~" + assfile_rel.generic_string();
		} else {
			scriptfn = "/" + script->GetFilename().generic_string();
		}

		scripts_string += scriptfn;
	}
	// Aegisub keeps the list in the file's properties without an undo step; so does Suble
	if (doc_.Ass().Properties.automation_scripts != scripts_string)
		const_cast<AssFile &>(doc_.Ass()).Properties.automation_scripts = std::move(scripts_string);
}

}
