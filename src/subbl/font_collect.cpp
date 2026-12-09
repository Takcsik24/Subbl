#include "font_collect.h"

#include "zip.h"

#include "../ass_file.h"
#include "../font_file_lister.h"

#include <libaegisub/format.h>
#include <libaegisub/format_path.h>
#include <libaegisub/fs.h>

#include <fstream>
#include <set>

// the font listers pull in windows.h, whose macros take these names
#ifdef _WIN32
#undef CreateDirectory
#undef GetMessage
#endif

namespace subbl {

namespace {

std::string ReadWhole(agi::fs::path const& path) {
	std::ifstream in(path, std::ios::binary);
	return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

}

FontCollectResult CollectFonts(AssFile const& ass, FontCollectMode mode, agi::fs::path const& destination,
                               FontCollectLog log) {
	// Aegisub FontsCollectorThread
	FontCollectResult result;
	auto say = [&](std::string const& text, int colour) { if (log) log(text, colour); };

	try {
		result.paths = FontCollector([&](std::string text, int colour) { say(text, colour); })
			.GetFontPaths(&ass);
	}
	catch (agi::Exception const& err) {
		say(agi::format("* An error occurred when enumerating the used fonts: %s.\n", err.GetMessage()), 2);
		return result;
	}

	if (result.paths.empty()) return result;
	if (mode == FontCollectMode::CheckOnly) {
		result.ok = true;
		return result;
	}

	switch (mode) {
	case FontCollectMode::SymlinkToFolder: say("Symlinking fonts to folder...\n", 0); break;
	case FontCollectMode::CopyToZip: say("Copying fonts to archive...\n", 0); break;
	default: say("Copying fonts to folder...\n", 0); break;
	}

	std::vector<ZipEntry> zipped;
	bool allOk = true;
	int64_t total_size = 0;
	std::set<std::string> written;

	for (auto path : result.paths) {
		int ret = 0;
		total_size += static_cast<int64_t>(agi::fs::Size(path));

		if (mode == FontCollectMode::CopyToZip) {
			const std::string name = path.filename().string();
			if (!written.insert(name).second) ret = 2;
			else {
				zipped.push_back(ZipEntry{name, ReadWhole(path)});
				ret = 1;
			}
		}
		else {
			const auto dest = destination / path.filename();
			if (agi::fs::FileExists(dest))
				ret = 2;
			else if (mode == FontCollectMode::SymlinkToFolder) {
				try {
					agi::fs::CreateDirectory(destination);
					std::filesystem::create_symlink(path, dest);
					ret = 3;
				}
				catch (...) { ret = 0; }
			}
			else {
				try {
					agi::fs::CreateDirectory(destination);
					agi::fs::Copy(path, dest);
					ret = 1;
				}
				catch (...) { ret = 0; }
			}
		}

		if (ret == 1) say(agi::format("* Copied %s.\n", path), 1);
		else if (ret == 2) say(agi::format("* %s already exists on destination.\n", path.filename()), 3);
		else if (ret == 3) say(agi::format("* Symlinked %s.\n", path), 1);
		else {
			say(agi::format("* Failed to copy %s.\n", path), 2);
			allOk = false;
		}
	}

	if (mode == FontCollectMode::CopyToZip && !zipped.empty()) {
		std::string error;
		auto bytes = WriteZip(zipped, error);
		if (!bytes) {
			say(agi::format("* Failed to open %s.\n", destination), 2);
			allOk = false;
		}
		else {
			try {
				agi::fs::CreateDirectory(destination.parent_path());
				std::ofstream out(destination, std::ios::binary);
				out.write(bytes->data(), static_cast<std::streamsize>(bytes->size()));
				if (!out) throw std::runtime_error("write failed");
			}
			catch (...) {
				say(agi::format("* Failed to open %s.\n", destination), 2);
				allOk = false;
			}
		}
	}

	say(allOk ? "Done. All fonts copied." : "Done. Some fonts could not be copied.", allOk ? 1 : 2);
	if (total_size > 32 * 1024 * 1024)
		say("\nOver 32 MB of fonts were copied. Some of the fonts may not be loaded by the player if they are all "
		    "attached to a Matroska file.", 2);
	say("\n", 0);

	result.ok = allOk;
	return result;
}

}
