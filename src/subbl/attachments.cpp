#include "attachments.h"

#include "document.h"

#include "../ass_attachment.h"
#include "../ass_file.h"

#include <libaegisub/format.h>
#include <libaegisub/fs.h>

#include <algorithm>

namespace subbl {

bool IsSafeAttachmentFilename(std::string const& filename) {
	// Aegisub dialog_attachments.cpp
	if (filename.empty() || filename == "." || filename == "..") return false;
	if (filename.find_first_of("/\\:") != std::string::npos) return false;
	if (std::any_of(filename.begin(), filename.end(), [](unsigned char c) { return c < 0x20; })) return false;

#ifdef _WIN32
	if (filename.back() == ' ' || filename.back() == '.') return false;

	auto basename = filename.substr(0, filename.find('.'));
	for (auto &c : basename)
		if (c >= 'a' && c <= 'z') c -= 'a' - 'A';
	if (basename == "CON" || basename == "PRN" || basename == "AUX" || basename == "NUL" || basename == "CLOCK$")
		return false;
	if (basename.size() == 4 && (basename.starts_with("COM") || basename.starts_with("LPT")) &&
	    basename[3] >= '1' && basename[3] <= '9')
		return false;
#endif

	return true;
}

std::vector<AttachmentInfo> Attachments(AssFile const& ass) {
	std::vector<AttachmentInfo> out;
	for (auto const& attach : ass.Attachments)
		out.push_back({attach.GetFileName(true), attach.GetSize(), attach.GroupHeader()});
	return out;
}

void AttachFiles(Document &doc, std::vector<agi::fs::path> const& files, bool fonts) {
	if (files.empty()) return;
	AssFile &ass = doc.Edit();
	for (auto const& file : files) ass.InsertAttachment(file);
	doc.Commit(fonts ? "attach font file" : "attach graphics file", DocumentChange::Kind::Everything);
}

agi::fs::path AttachmentDestination(AssFile const& ass, size_t index, agi::fs::path const& directory) {
	if (index >= ass.Attachments.size()) return {};
	const std::string name = ass.Attachments[index].GetFileName();
	if (!IsSafeAttachmentFilename(name)) return {};
	return directory / agi::fs::path(name);
}

bool ExtractAttachment(AssFile const& ass, size_t index, agi::fs::path const& path) {
	if (index >= ass.Attachments.size() || path.empty()) return false;
	ass.Attachments[index].Extract(path);
	return true;
}

void DeleteAttachments(Document &doc, std::vector<int> indexes) {
	if (indexes.empty()) return;
	std::sort(indexes.begin(), indexes.end());
	AssFile &ass = doc.Edit();
	size_t removed = 0;
	for (int index : indexes) {
		const size_t at = static_cast<size_t>(index) - removed;
		if (at >= ass.Attachments.size()) continue;
		ass.Attachments.erase(ass.Attachments.begin() + at);
		++removed;
	}
	doc.Commit("remove attachment", DocumentChange::Kind::Everything);
}

std::string PrettySize(size_t bytes) {
	// Aegisub utils.cpp PrettySize
	const char *suffix[] = {" B", " kB", " MB", " GB", " TB", " PB"};
	double size = static_cast<double>(bytes);
	int i = 0;
	for (; i + 1 < 6 && size > 1024; ++i) size /= 1024.0;
	return agi::format("%.*f%s", i == 0 ? 0 : (size >= 10 ? 1 : 2), size, suffix[i]);
}

}
