#pragma once

#include <cstddef>
#include <string>
#include <vector>

// Only the game-facing layout basename is CP932. Both directory arguments
// and all paths passed to the filesystem are native UTF-8.
bool rs2_layout_path(char *out, std::size_t capacity, const char *base,
                     const char *dir, const char *cp932_name);
bool rs2_list_layouts(const char *dir, std::vector<std::string> *cp932_names);

enum class Rs2LayoutRename { Renamed, Exists, Failed };
Rs2LayoutRename rs2_rename_layout(const char *base, const char *dir,
                                  const char *old_name, const char *new_name);
