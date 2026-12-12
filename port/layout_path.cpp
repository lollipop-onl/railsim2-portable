#include "layout_path.h"
#include "path.h"
#include "rs2_text.h"

#include <cerrno>
#include <cstdio>
#ifdef __linux__
#include <fcntl.h>
#endif

namespace {

bool basename_ok(const std::string &name) {
	return !name.empty() && name != "." && name != ".." &&
	       name.find_first_of("/\\") == std::string::npos && !rs2_path_is_absolute(name.c_str());
}

}  // namespace

bool rs2_layout_path(char *out, std::size_t capacity, const char *base,
                     const char *dir, const char *cp932_name) {
	// Check for separators only after decoding. A CP932 trail byte can be 0x5c.
	const std::string name = rs2_cp932_to_utf8(cp932_name);
	if (!basename_ok(name) || rs2_utf8_to_cp932_lossless(name.c_str()) != cp932_name)
		return false;
	return rs2_path_join(out, capacity, base, dir, name.c_str()) != nullptr;
}

bool rs2_list_layouts(const char *dir, std::vector<std::string> *cp932_names) {
	if (!cp932_names) return false;
	std::vector<std::string> native;
	cp932_names->clear();
	if (!rs2_list_dir(dir, "*.rs2", false, &native)) return false;
	for (const auto &name : native) {
		if (!basename_ok(name)) continue;
		auto cp932 = rs2_utf8_to_cp932_lossless(name.c_str());
		if (!cp932.empty()) cp932_names->push_back(cp932);
	}
	return true;
}

Rs2LayoutRename rs2_rename_layout(const char *base, const char *dir,
                                  const char *old_name, const char *new_name) {
	char cwd[RS2_PATH_MAX], folder[RS2_PATH_MAX], from[RS2_PATH_MAX], to[RS2_PATH_MAX];
	if (!rs2_getcwd(cwd, sizeof(cwd)) ||
	    !rs2_path_join(folder, sizeof(folder), cwd, base, dir) ||
	    !rs2_layout_path(from, sizeof(from), folder, nullptr, old_name) ||
	    !rs2_layout_path(to, sizeof(to), folder, nullptr, new_name))
		return Rs2LayoutRename::Failed;

	// POSIX rename replaces the destination. Enforce exclusivity in the rename
	// itself so another process cannot create a file between a probe and rename.
#ifdef __APPLE__
	if (renamex_np(from, to, RENAME_EXCL) == 0) return Rs2LayoutRename::Renamed;
#elif defined(__linux__)
	if (renameat2(AT_FDCWD, from, AT_FDCWD, to, RENAME_NOREPLACE) == 0)
		return Rs2LayoutRename::Renamed;
#else
	return Rs2LayoutRename::Failed;
#endif
	return errno == EEXIST ? Rs2LayoutRename::Exists : Rs2LayoutRename::Failed;
}
