// Sample.rs2 train groups through the native parser and writer (#10 / #54).
#define RS2_PATH_NO_FOPEN_WRAP 1
#include "stdafx.h"
#include "CSaveFile.h"
#include "CTrainGroup.h"

#include <cstdio>
#include <fstream>
#include <iterator>
#include <memory>

namespace {

bool check_group(std::string script) {
	char name[] = "";
	CTrainGroup *root = nullptr;
	CTrainGroup **tail = &root;
	CTrainGroup *group = new CTrainGroup(name);
	try {
		// Read deletes the receiver if the opening token is absent.
		char *end = group->Read(script.data(), &tail);
		if (!end || *end || root != group) {
			delete root;
			return false;
		}
	} catch (CSynErr &err) {
		std::fprintf(stderr, "TrainGroup parse failed: %s\n", err.Get());
		delete group;
		return false;
	}
	std::unique_ptr<CTrainGroup> owned(root);
	if (!root->IsSet()) {
		std::fprintf(stderr, "%s: reading DepartureTime cleared Enabled\n", root->GetName());
		return false;
	}

	FILE *file = std::tmpfile();
	if (!file) return false;
	root->Save(file);
	std::rewind(file);
	std::string saved;
	char line[256];
	while (std::fgets(line, sizeof(line), file)) saved += line;
	std::fclose(file);

	for (const char *field : {"Enabled", "DepartureTime", "DoorWait", "OpenDoor", "Reverse"}) {
		const std::string prefix = std::string("\t\t") + field + " = ";
		const auto start = script.find(prefix);
		if (start == std::string::npos) return false;
		auto expected = script.substr(start, script.find('\n', start) - start);
		// Sample uses uppercase hex, the native writer uses lowercase.
		if (prefix == "\t\tDepartureTime = ") {
			for (auto i = prefix.size(); i < expected.size(); ++i) {
				if (expected[i] >= 'A' && expected[i] <= 'F') expected[i] += 'a' - 'A';
			}
		}
		if (saved.find(expected + "\n") == std::string::npos) {
			std::fprintf(stderr, "%s: missing %s\n", root->GetName(), expected.c_str());
			return false;
		}
	}
	return true;
}

}  // namespace

int main(int argc, char **argv) {
	if (argc != 2) return 2;
	std::ifstream in(argv[1]);
	if (!in) return 77;
	const std::string sample((std::istreambuf_iterator<char>(in)), {});
	std::size_t pos = 0;
	int count = 0;
	while ((pos = sample.find("TrainGroup{", pos)) != std::string::npos) {
		// Keep the group state. Individual Train blocks require loaded plugins.
		const auto end = sample.find("\t\tTrain{", pos);
		if (end == std::string::npos) return 1;
		const bool ok = check_group(sample.substr(pos, end - pos) + "}\n");
		g_AddressMap.clear();
		if (!ok) return 1;
		pos = end;
		++count;
	}
	std::printf("Sample.rs2: checked %d enabled train groups\n", count);
	return count == 5 ? 0 : 1;
}
