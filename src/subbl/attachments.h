// Attachments kept inside the script (Aegisub dialog_attachments.cpp and ass_attachment.cpp).
#pragma once
#include <string>
#include <vector>

#include <libaegisub/fs_fwd.h>

class AssFile;

namespace subbl {

class Document;

struct AttachmentInfo {
	std::string name;     ///< the file name without the SSA mangling
	size_t size = 0;      ///< bytes
	std::string group;    ///< "[Fonts]" or "[Graphics]"
};

/// Aegisub's is_safe_attachment_filename: a name that cannot escape the folder it is written into.
bool IsSafeAttachmentFilename(std::string const& filename);

std::vector<AttachmentInfo> Attachments(AssFile const& ass);

/// Attach these files; `fonts` picks the group. Commits "attach font file" / "attach graphics file".
void AttachFiles(Document &doc, std::vector<agi::fs::path> const& files, bool fonts);

/// Write the attachment to this path. False when the attachment's name is not safe and `directory` was given.
bool ExtractAttachment(AssFile const& ass, size_t index, agi::fs::path const& path);
/// The path to write attachment `index` into `directory`, or empty when its name is not safe.
agi::fs::path AttachmentDestination(AssFile const& ass, size_t index, agi::fs::path const& directory);

/// Commits "remove attachment".
void DeleteAttachments(Document &doc, std::vector<int> indexes);

/// Aegisub's PrettySize: "12 kB" and the like.
std::string PrettySize(size_t bytes);

}
