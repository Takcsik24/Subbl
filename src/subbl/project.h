// Subbl core: project file model and ZIP container (wx-free)
//
// Container (extension ".subbl"):
//   script.ass     canonical subtitle data as normal ASS text, the source of truth; stored byte for byte
//   project.json   pages, strips, chapters and editor state
//   pages/..., thumbs/...   embedded page images and cached thumbnails (any other entries are kept as they are)
#pragma once

#include "json.h"
#include "page_layout.h"
#include "zip.h"

#include <optional>
#include <string>
#include <vector>

namespace subbl {

constexpr const char *kProjectExtension = ".subbl";
constexpr int kProjectVersion = 1;

struct PageInfo {
	std::string name;      ///< display name, for example the original file name
	std::string source;    ///< embedded: entry name inside the archive; linked: file path
	bool embedded = false;
	int width = 0;         ///< real pixel size of the image
	int height = 0;
	int strip = 0;         ///< 0 = single page; pages with the same non-zero id belong to one stitched strip
};

struct Chapter {
	int page = 0;          ///< 0-based page index where the chapter starts
	std::string title;
};

struct EditorState {
	double zoom = 1.0;
	bool number_boxes = true;
	bool linked_move = false;
	int selected_line = -1;   ///< grid row, -1 for none
	bool link_images = false; ///< new pages are linked to their files instead of embedded
	int page_spacing = 20;     ///< gap between stacked pages on the screen, in page pixels
};

struct Project {
	std::string script;                  ///< the ASS text
	std::vector<PageInfo> pages;
	std::vector<Chapter> chapters;
	EditorState editor;
	std::vector<ZipEntry> files;         ///< embedded images, thumbnails and anything else in the archive
	json::Value extra;                   ///< unknown top-level project.json keys, kept for newer or other versions

	PageLayout Layout() const;
	ZipEntry const* FindFile(std::string const& name) const;
};

/// Serialise to the container bytes. Fails (nullopt, `error` set) if an embedded page has no file,
/// a page has a non-positive size, a chapter points outside the pages, or an entry name is bad.
std::optional<std::string> SaveProject(Project const& project, std::string &error);

/// Read a container. Fails on a damaged archive, a missing script.ass or project.json, invalid JSON,
/// a newer project version than this build understands, or the same consistency problems as saving.
std::optional<Project> LoadProject(std::string const& bytes, std::string &error);

}
