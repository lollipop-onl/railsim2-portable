// Path join / list / fullpath self-test (#32, case policy #41). Does not link CSaveFile.

#include "path.h"
#include "layout_path.h"

#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

namespace {

const int kSkip = 77;

bool expect(bool ok, const char *label) {
	if (!ok) std::fprintf(stderr, "self-test: %s\n", label);
	return ok;
}

bool layout_names(const std::filesystem::path &tmp) {
	namespace fs = std::filesystem;
	const auto base = tmp / u8"\u65e5\u672c";
	const auto dir = base / "Layout";
	fs::create_directories(dir);
	const char sora[] = "\x83\x5c\x83\x89.rs2";
	const auto native = dir / u8"\u30bd\u30e9.rs2";
	char path[RS2_PATH_MAX];
	if (!expect(rs2_layout_path(path, sizeof(path), base.c_str(), "Layout", sora) &&
	            fs::path(path) == native, "CP932 trail 0x5c and UTF-8 base")) return false;
	FILE *f = rs2_fopen(path, "wb");
	if (!expect(f != nullptr, "create Japanese layout")) return false;
	std::fputs("S", f);
	std::fclose(f);

	{
		Rs2LayoutWriter interrupted(path);
		if (!interrupted.stream()) return false;
		std::fputs("partial", interrupted.stream());
	}
	if (!expect(std::ifstream(native).get() == 'S' &&
	            std::distance(fs::directory_iterator(dir), fs::directory_iterator()) == 1,
	            "abandoning a save keeps the old file and removes staging data")) return false;
	{
		Rs2LayoutWriter first(path);
		if (!first.stream()) return false;
		std::fputs("unconfirmed", first.stream());
		if (!expect(first.commit(false) == Rs2LayoutRename::Exists &&
		            std::ifstream(native).get() == 'S', "no unconfirmed overwrite")) return false;
	}
	{
		Rs2LayoutWriter writer(path);
		if (!writer.stream()) return false;
		std::fputs("Saved", writer.stream());
		if (!expect(fs::file_size(native) == 1 &&
		            writer.commit(true) == Rs2LayoutRename::Renamed &&
		            fs::file_size(native) == 5, "publish completed file on commit")) return false;
	}
	{
		Rs2LayoutWriter blocked(dir.c_str());
		if (!blocked.stream()) return false;
		if (!expect(blocked.commit(true) == Rs2LayoutRename::Failed &&
		            fs::is_directory(dir), "report a failed rename")) return false;
	}

	std::ofstream(dir / u8"\U0001f686.rs2") << "unsupported";
	std::vector<std::string> names;
	if (!expect(rs2_list_layouts(dir.c_str(), &names) && names.size() == 1 && names[0] == sora,
	            "list only layouts with reversible CP932 basenames")) return false;
	if (!expect(rs2_layout_path(path, sizeof(path), dir.c_str(), nullptr, names[0].c_str()) &&
	            std::ifstream(path).get() == 'S', "open listed Japanese layout")) return false;

	for (auto invalid : {"", "..", "../bad.rs2", "\x83\x5c\\bad.rs2", "C:bad.rs2", "\x83"}) {
		if (!expect(!rs2_layout_path(path, sizeof(path), base.c_str(), "Layout", invalid),
		            "reject invalid basename")) return false;
	}
	if (!expect(!rs2_layout_path(path, 4, base.c_str(), "Layout", sora),
	            "reject truncated path")) return false;

	std::ofstream(dir / "Other.rs2") << "O";
	if (!expect(rs2_rename_layout(base.c_str(), "Layout", sora, "") == Rs2LayoutRename::Failed &&
	            rs2_rename_layout(base.c_str(), "Layout", sora, "Other.rs2") == Rs2LayoutRename::Exists &&
	            std::ifstream(native).get() == 'S' && std::ifstream(dir / "Other.rs2").get() == 'O',
	            "invalid or existing rename target preserves both files")) return false;
	if (!expect(rs2_rename_layout(base.c_str(), "Layout", "Other.rs2", "\x83\x5c.rs2") ==
	                Rs2LayoutRename::Renamed && !fs::exists(dir / "Other.rs2") &&
	            std::ifstream(dir / u8"\u30bd.rs2").get() == 'O',
	            "rename to CP932 basename")) return false;
	return expect(rs2_layout_path(path, sizeof(path), base.c_str(), "Layout", sora) &&
	              rs2_remove(path) == 0 && !fs::exists(native), "delete Japanese layout");
}

int self_test() {
	char buf[RS2_PATH_MAX];
	if (!expect(rs2_path_join(buf, sizeof(buf), "/base", "Layout", "Sample.rs2") &&
	                std::strcmp(buf, "/base/Layout/Sample.rs2") == 0,
	            "join three parts"))
		return 1;
	if (!expect(rs2_path_join(buf, sizeof(buf), "C:\\RailSim2\\", "Layout") &&
	                std::strcmp(buf, "C:/RailSim2/Layout") == 0,
	            "join converts backslash"))
		return 1;
	if (!expect(rs2_path_is_absolute("/tmp") && rs2_path_is_absolute("D:\\x") &&
	                !rs2_path_is_absolute("Layout"),
	            "is_absolute"))
		return 1;

	std::error_code ec;
	auto tmp = std::filesystem::temp_directory_path(ec) / "rs2-path-test";
	std::filesystem::remove_all(tmp, ec);
	std::filesystem::create_directories(tmp / "Layout", ec);
	std::filesystem::create_directories(tmp / "Rail" / "Default_JR_Narrow", ec);
	{
		std::ofstream f((tmp / "Layout" / "Sample.rs2").string());
		f << "ok\n";
	}
	{
		std::ofstream f((tmp / "Rail" / "Default_JR_Narrow" / "Rail2.txt").string());
		f << "ok\n";
	}

	if (!expect(rs2_chdir(tmp.string().c_str()) == 0, "chdir tmp")) return 1;

	char full[RS2_PATH_MAX];
	if (!rs2_fullpath(full, "Layout/Sample.rs2", sizeof(full))) {
		std::fprintf(stderr, "self-test: fullpath failed\n");
		return 1;
	}
	if (!expect(std::strstr(full, "Layout/Sample.rs2") != nullptr, "fullpath suffix"))
		return 1;

	std::vector<std::string> names;
	if (!rs2_path_join(buf, sizeof(buf), tmp.string().c_str(), "Layout")) return 1;
	if (!expect(rs2_list_dir(buf, "*.rs2", false, &names) && names.size() == 1 &&
	                names[0] == "Sample.rs2",
	            "list *.rs2"))
		return 1;

	if (!rs2_path_join(buf, sizeof(buf), tmp.string().c_str(), "Rail")) return 1;
	if (!expect(rs2_list_dir(buf, "*", true, &names) && names.size() == 1 &&
	                names[0] == "Default_JR_Narrow",
	            "list plugin subdirs"))
		return 1;
	for (const auto &n : names) {
		if (n == "." || n == "..") {
			std::fprintf(stderr, "self-test: listed %s\n", n.c_str());
			return 1;
		}
	}

	char sample[RS2_PATH_MAX];
	if (!rs2_path_join(sample, sizeof(sample), tmp.string().c_str(), "Layout", "Sample.rs2"))
		return 1;
	FILE *f = rs2_fopen(sample, "rb");
	if (!expect(f != nullptr, "fopen joined Sample.rs2")) return 1;
	std::fclose(f);

	if (!expect(rs2_chdir("Layout") == 0, "chdir relative Layout")) return 1;
	f = rs2_fopen("Sample.rs2", "rb");
	if (!expect(f != nullptr, "fopen relative after virtual cwd")) return 1;
	std::fclose(f);

	// #41: list_dir patterns stay case-insensitive (Win32 _findfirst-like);
	// open/chdir stay strict on case-sensitive volumes.
	if (!rs2_path_join(buf, sizeof(buf), tmp.string().c_str(), "Layout")) return 1;
	if (!expect(rs2_chdir(tmp.string().c_str()) == 0, "chdir tmp for case probe")) return 1;
	if (!expect(rs2_list_dir(buf, "*.RS2", false, &names) && names.size() == 1 &&
	                names[0] == "Sample.rs2",
	            "list *.RS2 finds Sample.rs2"))
		return 1;

	{
		std::ofstream probe((tmp / "Layout" / "CaseProbe.txt").string());
		probe << "probe\n";
	}
	char probe_wrong[RS2_PATH_MAX];
	if (!rs2_path_join(probe_wrong, sizeof(probe_wrong), tmp.string().c_str(), "Layout",
	                   "caseprobe.txt"))
		return 1;
	FILE *wrong = rs2_fopen(probe_wrong, "rb");
	const bool fs_case_insensitive = (wrong != nullptr);
	if (wrong) std::fclose(wrong);
	if (!expect(rs2_asset_fullpath(full, "layout/CASEprobe.txt", sizeof(full)) &&
	            std::ifstream(full).get() == 'p', "plugin paths accept case differences in each component"))
		return 1;
	if (!fs_case_insensitive) {
		if (!expect(rs2_fopen(probe_wrong, "rb") == nullptr,
		            "strict fopen rejects wrong case on case-sensitive FS"))
			return 1;
		if (!expect(rs2_chdir("layout") != 0,
		            "strict chdir rejects wrong case on case-sensitive FS"))
			return 1;
		std::ofstream(tmp / "Layout" / "CaseProbe.TXT") << "alternate";
		if (!expect(!rs2_asset_fullpath(full, "Layout/caseprobe.txt", sizeof(full)) &&
		            rs2_asset_fullpath(full, "Layout/CaseProbe.TXT", sizeof(full)) &&
		            std::ifstream(full).get() == 'a', "only an exact spelling resolves ambiguous assets"))
			return 1;
	}

	bool ok = layout_names(tmp);
	std::filesystem::remove_all(tmp, ec);
	return ok ? 0 : 1;
}

int list_distribution(const char *root) {
	namespace fs = std::filesystem;
	std::error_code ec;
	if (!fs::is_directory(root, ec)) {
		std::fprintf(stderr, "skip: no fixture at %s\n", root);
		return kSkip;
	}

	char base[RS2_PATH_MAX];
	if (rs2_path_join(base, sizeof(base), root, "en", "RailSim2") && rs2_is_dir(base)) {
		// keep base
	} else if (rs2_path_join(base, sizeof(base), root, "RailSim2") && rs2_is_dir(base)) {
		// keep base
	} else {
		std::fprintf(stderr, "skip: no RailSim2 under %s\n", root);
		return kSkip;
	}

	char layout[RS2_PATH_MAX];
	if (!rs2_path_join(layout, sizeof(layout), base, "Layout")) return 1;
	std::vector<std::string> names;
	if (!rs2_list_dir(layout, "*.rs2", false, &names)) {
		std::fprintf(stderr, "list Layout failed: %s\n", layout);
		return 1;
	}
	bool found_sample = false;
	for (const auto &n : names) {
		if (n == "Sample.rs2") found_sample = true;
	}
	if (!found_sample) {
		std::fprintf(stderr, "Sample.rs2 missing under %s (%zu entries)\n", layout,
		             names.size());
		return 1;
	}

	char rail[RS2_PATH_MAX];
	if (!rs2_path_join(rail, sizeof(rail), base, "Rail")) return 1;
	if (!rs2_list_dir(rail, "*", true, &names) || names.empty()) {
		std::fprintf(stderr, "Rail plugin dirs missing under %s\n", rail);
		return 1;
	}
	for (const auto &n : names) {
		if (n == "." || n == "..") return 1;
	}

	char sample[RS2_PATH_MAX];
	if (!rs2_path_join(sample, sizeof(sample), base, "Layout", "Sample.rs2")) return 1;
	FILE *f = rs2_fopen(sample, "rb");
	if (!f) {
		std::fprintf(stderr, "fopen failed: %s\n", sample);
		return 1;
	}
	std::fclose(f);
	std::printf("path: listed Layout and Rail under %s\n", base);
	return 0;
}

}  // namespace

int main(int argc, char **argv) {
	if (argc >= 2 && std::strcmp(argv[1], "--self-test") == 0) return self_test();
	if (argc < 2) {
		std::fprintf(stderr, "usage: rs2_path_test --self-test | <Distribution>\n");
		return 2;
	}
	int st = self_test();
	if (st) return st;
	return list_distribution(argv[1]);
}
