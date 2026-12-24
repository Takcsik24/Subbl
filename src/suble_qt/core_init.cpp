#include "core_init.h"

#include "options.h"

#include <libaegisub/dispatch.h>
#include <libaegisub/util.h>
#include <libaegisub/log.h>

// Application globals declared in options.h; nothing in the core reads options.
namespace config {
	agi::Options *opt = nullptr;
	agi::MRUManager *mru = nullptr;
	agi::Path *path = nullptr;
	Automation4::AutoloadScriptManager *global_scripts = nullptr;
}

namespace suble_qt {

void InitCore() {
	static bool done = false;
	if (done) return;
	done = true;
	agi::dispatch::Init([](agi::dispatch::Thunk) { });
	agi::log::log = new agi::log::LogSink;
	// Aegisub's main.cpp does this before anything else: the case folding and the normalising that
	// finding and replacing go through need a locale from Boost.Locale, not the default one.
	agi::util::InitLocale();
}

}
