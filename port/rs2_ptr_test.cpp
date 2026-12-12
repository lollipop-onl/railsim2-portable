// Pointer ID format / HexPointer roundtrip self-test (#40).

#include "rs2_ptr.h"

#include <cstdio>
#include <cstring>
#include <string>

namespace {

bool expect(bool ok, const char *label) {
	if (!ok) std::fprintf(stderr, "self-test: %s\n", label);
	return ok;
}

// Mirror HexPointer digit scan + rs2_parse_ptr (Script.cpp path without udx).
bool parse_like_hex_pointer(const char *input, void **out) {
	if (!input || !*input) return false;
	const char *p = input;
	auto is_hex = [](char c) {
		return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
	};
	if (!is_hex(*p)) return false;
	while (is_hex(*p)) ++p;
	std::string hex(input, static_cast<size_t>(p - input));
	return rs2_parse_ptr(hex.c_str(), out);
}

int self_test() {
	char buf[16];
	void *sample = reinterpret_cast<void *>(static_cast<uintptr_t>(0x0195DCA8u));
	if (!expect(rs2_format_ptr(buf, sizeof(buf), sample), "format ok")) return 1;
	if (!expect(std::strcmp(buf, "0195dca8") == 0, "8-digit lowercase")) return 1;
	if (!expect(std::strlen(buf) == 8, "width 8")) return 1;

	void *nullp = nullptr;
	if (!expect(rs2_format_ptr(buf, sizeof(buf), nullp) && std::strcmp(buf, "00000000") == 0,
	            "null -> 00000000"))
		return 1;

	// Outside a layout save, formatting a raw ID retains its low 32 bits.
	void *wide = reinterpret_cast<void *>(static_cast<uintptr_t>(0x7fff00000195DCA8ull));
	if (!expect(rs2_format_ptr(buf, sizeof(buf), wide) && std::strcmp(buf, "0195dca8") == 0,
	            "truncate high bits"))
		return 1;

	{
		Rs2SaveIds save;
		if (!expect(rs2_ptr32(nullptr) == 0 && rs2_ptr32(sample) == 1,
		            "a new layout reserves zero for null")) return 1;
		if (sizeof(uintptr_t) > 4) {
			const void *zero_low = reinterpret_cast<void *>(static_cast<uintptr_t>(0x100000000ull));
			if (!expect(rs2_format_ptr(buf, sizeof(buf), wide) &&
			                std::strcmp(buf, "00000002") == 0 && rs2_ptr32(zero_low) == 3,
			            "equal low words or zero low words never alias a saved ID")) return 1;
			if (!expect(rs2_ptr32(wide) == 2 && rs2_ptr32(sample) == 1 &&
			                rs2_ptr32(nullptr) == 0,
			            "references and definitions reuse the same IDs")) return 1;
		}
	}
	{
		Rs2SaveIds save;
		if (!expect(rs2_ptr32(wide) == 1, "IDs start over in the next layout")) return 1;
	}
	if (!expect(rs2_ptr32(sample) == 0x0195dca8, "the save table expires with the layout"))
		return 1;

	void *got = nullptr;
	if (!expect(parse_like_hex_pointer("0195DCA8", &got) && got == sample, "read 8 upper"))
		return 1;
	if (!expect(parse_like_hex_pointer("0195dca8", &got) && got == sample, "read 8 lower"))
		return 1;
	if (!expect(parse_like_hex_pointer("000000000195DCA8", &got) && got == sample,
	            "read 16-digit padded"))
		return 1;
	void *wide_got = nullptr;
	if (!expect(parse_like_hex_pointer("7fff00000195dca8", &wide_got) && wide_got == wide,
	            "read full 16-digit"))
		return 1;
	if (!expect(!parse_like_hex_pointer("", &got), "reject empty")) return 1;
	if (!expect(!parse_like_hex_pointer("xyz", &got), "reject non-hex")) return 1;

	return 0;
}

}  // namespace

int main(int argc, char **argv) {
	if (argc == 2 && std::strcmp(argv[1], "--self-test") == 0) return self_test();
	std::fprintf(stderr, "usage: %s --self-test\n", argv[0]);
	return 2;
}
