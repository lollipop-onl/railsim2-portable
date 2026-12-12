#pragma once

#include <cstddef>
#include <cstdio>
#include <string>
#include <vector>

// Layouts and editor presets use CP932 basenames. Both directory arguments
// and all paths passed to the filesystem are native UTF-8.
bool rs2_layout_path(char *out, std::size_t capacity, const char *base,
                     const char *dir, const char *cp932_name);
bool rs2_list_saved_files(const char *dir, const char *pattern,
                          std::vector<std::string> *cp932_names);
inline bool rs2_list_layouts(const char *dir, std::vector<std::string> *cp932_names) {
	return rs2_list_saved_files(dir, "*.rs2", cp932_names);
}

enum class Rs2LayoutRename { Renamed, Exists, Failed };
Rs2LayoutRename rs2_rename_layout(const char *base, const char *dir,
                                  const char *old_name, const char *new_name);

// Stage the complete layout in the same directory. Closing a stream can be
// the first indication of a full disk, even after every fprintf succeeded.
class Rs2LayoutWriter {
public:
	explicit Rs2LayoutWriter(const char *path);
	~Rs2LayoutWriter();
	Rs2LayoutWriter(const Rs2LayoutWriter &) = delete;
	Rs2LayoutWriter &operator=(const Rs2LayoutWriter &) = delete;
	FILE *stream() const { return file; }
	Rs2LayoutRename commit(bool overwrite);

private:
	std::string destination, pending;
	FILE *file = nullptr;
};
