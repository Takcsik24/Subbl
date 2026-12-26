// Automation 4 Lua for the Qt app, as Aegisub's auto4_base and auto4_lua have it.
//
// The scripts, their macros and the two script managers follow Aegisub's LuaScript, LuaCommand,
// AutoloadScriptManager and LocalScriptManager line by line; what differs is only what the toolkit
// does: no cmd::Command (a macro is a plain object the Automation menu makes an entry for), no wx
// dialogs (Qt ones instead), and the document is Suble's. The subtitles object (LuaAssFile) and the
// aegisub.* functions are Aegisub's own, shared with it through auto4_host.h.
//
// What Suble leaves as Aegisub has it with no video or audio open: frame_from_ms, ms_from_frame,
// video_size, keyframes and get_audio_selection report nothing (requirements section 15).
#pragma once

#include "auto4_host.h"
#include "i18n.h"

#include <libaegisub/format.h>

#include <QString>

#include <libaegisub/fs.h>
#include <libaegisub/path.h>

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

struct lua_State;
class QWidget;
namespace agi { class ProgressSink; }
namespace suble { class Document; }

namespace suble_qt::automation {

class Script;

/// An Aegisub message in the interface language with its %s and %d filled in, as Aegisub's fmt_tl:
/// the catalogues know the messages with those, as Aegisub writes them.
template <typename... Args> QString Tf(const char *msgid, Args &&...args) {
	return QString::fromStdString(agi::format(T(msgid).toStdString().c_str(), std::forward<Args>(args)...));
}

/// Aegisub's option defaults ("Path/Automation/..." and "Automation/Trace Level"), as QSettings keys.
QString AutoloadPath();   ///< "?user/automation/autoload/|?data/automation/autoload/"
QString IncludePath();    ///< "?user/automation/include/|?data/automation/include/"
QString BasePath();       ///< "?data/automation/"
int TraceLevel();         ///< 3

/// The document and editor a macro works on (Aegisub's agi::Context, as Automation4::Host has it).
/// Safe to call from the thread a macro runs on: what needs the GUI is done on the GUI thread.
class DocumentHost final : public Automation4::Host {
public:
	struct Hooks {
		std::function<QString()> filename;                   ///< the subtitles' file, empty when unsaved
		std::function<void(QString const &, int)> status;    ///< show text in the status bar for so long
		QWidget *window = nullptr;                           ///< what dialogs and messages belong to
	};
	DocumentHost(suble::Document &doc, Hooks hooks);

	AssFile &Ass() override;
	agi::Path &Paths() override;
	agi::fs::path SubtitleFilename() const override;

	AssDialogue *ActiveLine() const override;
	std::set<AssDialogue *> const &SelectedLines() const override;
	void SetSelection(std::set<AssDialogue *> selection, AssDialogue *active) override;
	void Commit(std::string const &description, int modification_type) override;
	bool Status(std::string const &text, int timeout_ms) override;

	void Warn(std::string const &message) override;
	void Error(std::string const &message) override;
	bool Confirm(std::string const &title, std::string const &message, std::string const &ok_label,
	             std::string const &cancel_label) override;
	std::string Translate(std::string const &msgid) const override;
	std::string GetClipboard() override;
	bool SetClipboard(std::string const &text) override;
	bool TextExtents(AssStyle *style, std::string const &text, double &width, double &height,
	                 double &descent, double &extlead) override;

	suble::Document &Doc() { return doc_; }
	QWidget *Window() const { return hooks_.window; }
	/// Take the selection from the document again (before each macro call).
	void ReadSelection();

private:
	suble::Document &doc_;
	Hooks hooks_;
	agi::Path paths_;
	std::set<AssDialogue *> selection_;
	AssDialogue *active_ = nullptr;
};

/// A macro a script registered (Aegisub's LuaCommand).
class Macro {
public:
	Macro(lua_State *L, Script *script);
	~Macro();
	Macro(Macro const &) = delete;
	Macro &operator=(Macro const &) = delete;

	/// "automation/lua/<script file name without extension>/<macro name>", as Aegisub names the command
	std::string const &Name() const { return cmd_name_; }
	/// The macro's name as the script gave it: the Automation menu's entry (a '/' makes a submenu)
	QString const &Display() const { return display_; }
	/// The description, or what the validation function last said
	QString const &Help() const { return help_; }
	bool HasValidation() const { return has_validate_; }
	/// A macro with an is-active function is a toggle: its menu entry is checked while it is active
	bool IsToggle() const { return has_isactive_; }
	Script *Owner() const { return script_; }

	bool Validate(DocumentHost &host);
	bool IsActive(DocumentHost &host);
	/// Run it on a background thread behind Aegisub's progress window, then write the changes back
	/// as one undo step (or as the undo points the script set) and take its selection.
	void Run(DocumentHost &host);

	static int LuaRegister(lua_State *L);

private:
	void PushFunction(const char *which) const;

	lua_State *L;
	Script *script_;
	int ref_ = 0;
	std::string cmd_name_;
	QString display_;
	QString help_;
	bool has_validate_ = false;
	bool has_isactive_ = false;
};

/// An export filter a script registered (Aegisub's LuaExportFilter). Listed now; run by File > Export
/// once that takes Automation filters.
struct ExportFilterInfo {
	std::string name;
	std::string description;
	int priority = 0;
	bool has_config = false;
	int ref = 0;
};

/// One script file (Aegisub's LuaScript).
class Script {
public:
	explicit Script(agi::fs::path filename);
	~Script();
	Script(Script const &) = delete;
	Script &operator=(Script const &) = delete;

	void Reload() { Create(); }

	agi::fs::path const &GetFilename() const { return filename_; }
	agi::fs::path GetPrettyFilename() const { return filename_.filename(); }
	std::string const &GetName() const { return name_; }
	std::string const &GetDescription() const { return description_; }
	std::string const &GetAuthor() const { return author_; }
	std::string const &GetVersion() const { return version_; }
	bool GetLoadedState() const { return L != nullptr; }
	std::vector<std::string> const &GetWarnings() const { return warnings_; }
	std::vector<Macro *> GetMacros() const;
	std::vector<ExportFilterInfo> const &GetFilters() const { return filters_; }

	// Used by the registration functions the script calls while it loads
	void RegisterMacro(std::unique_ptr<Macro> macro);
	void RegisterFilter(ExportFilterInfo filter) { filters_.push_back(std::move(filter)); }
	static Script *GetScriptObject(lua_State *L);

private:
	void Create();
	void Destroy();
	static int LuaInclude(lua_State *L);

	agi::fs::path filename_;
	std::vector<agi::fs::path> include_path_;
	lua_State *L = nullptr;
	std::string name_, description_, author_, version_;
	std::vector<std::string> warnings_;
	std::vector<std::unique_ptr<Macro>> macros_;
	std::vector<ExportFilterInfo> filters_;
};

/// Make a script for a file: a Lua script for .lua and .moon (Aegisub's ScriptFactory::CreateFromFile
/// with its one factory). The load errors and warnings are reported as Aegisub logs them. Null when the
/// file is not a script.
std::unique_ptr<Script> CreateFromFile(agi::fs::path const &filename, bool complain_about_unrecognised);
/// The Open dialog's filter for scripts
QString WildcardString();

/// A list of scripts (Aegisub's ScriptManager).
class ScriptManager {
public:
	virtual ~ScriptManager() = default;
	void Add(std::unique_ptr<Script> script);
	void Remove(Script *script);
	void RemoveAll();
	void Reload(Script *script);
	virtual void Reload() = 0;

	std::vector<std::unique_ptr<Script>> const &GetScripts() const { return scripts_; }
	std::vector<Macro *> GetMacros() const;

	/// Called whenever the list or a script in it changes (Aegisub's AddScriptChangeListener).
	/// Returns an id for RemoveScriptChangeListener.
	int AddScriptChangeListener(std::function<void()> listener);
	void RemoveScriptChangeListener(int id);

protected:
	void ScriptsChanged();
	std::vector<std::unique_ptr<Script>> scripts_;

private:
	std::vector<std::pair<int, std::function<void()>>> listeners_;
	int next_listener_ = 1;
};

/// The scripts in the autoload folders, for every document (Aegisub's AutoloadScriptManager).
class AutoloadScriptManager final : public ScriptManager {
public:
	explicit AutoloadScriptManager(QString path);
	void Reload() override;
	/// Look in other folders from the next Reload (the tests; Aegisub reads the option at start)
	void SetPath(QString path) { path_ = std::move(path); }

private:
	QString path_;
};

/// The scripts a subtitles file names in its "Automation Scripts" (Aegisub's LocalScriptManager). It
/// asks before loading them, as Aegisub does, and keeps that list in step when scripts are added or
/// removed in the Automation Manager.
class LocalScriptManager final : public ScriptManager {
public:
	LocalScriptManager(suble::Document &doc, std::function<QString()> filename, QWidget *window);
	/// Load the scripts the open file names (call it after a file is opened or a new one started).
	void Reload() override;
	/// Ask whether to load the file's scripts. Replaceable for the tests; the default asks with
	/// Aegisub's message box. Returns true to load them.
	std::function<bool(QString const &list)> ask_trust;

private:
	void SaveLoadedList();

	suble::Document &doc_;
	std::function<QString()> filename_;
	QWidget *window_;
};

/// Errors and warnings to show the person, as wxLogError and wxLogWarning do in Aegisub: gathered and
/// shown together in one message box once the program is idle, and written to the log as well.
void LogError(QString const &message);
void LogWarning(QString const &message);
/// The tests read them instead of a message box: with a handler set, nothing is shown.
void SetMessageHandler(std::function<void(QString const &message, bool error)> handler);

/// Run a task on a background thread behind Aegisub's progress window (BackgroundScriptRunner and
/// DialogProgress); the task is told the window, which the dialogs a script opens belong to. Throws
/// agi::UserCancelException when it was cancelled.
void RunInBackground(QWidget *parent, QString const &title,
                     std::function<void(agi::ProgressSink *, QWidget *window)> task);
/// The window a run is shown in, for the tests: called with it each time one opens.
void SetProgressWindowObserver(std::function<void(QWidget *window)> observer);

/// The scripts every document shares (Aegisub's config::global_scripts), loaded on first use.
AutoloadScriptManager &GlobalScripts();

}
