// Copyright (c) 2026 Douglas Beachy
// Licensed under the MIT License

#include <filesystem>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace fs = std::filesystem;

struct Callback {
	std::string role;
	int request;
	std::string proposedName;
	bool wroteCopy;
	bool skipDefault;
};

std::vector<Callback> ReadCallbacks(const fs::path &path)
{
	std::ifstream input(path);
	if (!input)
		throw std::runtime_error("Cannot read callback log: " + path.string());
	std::vector<Callback> callbacks;
	std::string line;
	while (std::getline(input, line)) {
		std::istringstream fields(line);
		std::string role, request, name, wroteCopy, skipDefault;
		if (!std::getline(fields, role, ',') || !std::getline(fields, request, ',') ||
			!std::getline(fields, name, ',') || !std::getline(fields, wroteCopy, ',') ||
			!std::getline(fields, skipDefault, ','))
			throw std::runtime_error("Malformed callback record: " + line);
		callbacks.push_back({ role, std::stoi(request), name, wroteCopy == "1", skipDefault == "1" });
	}
	return callbacks;
}

void Require(bool condition, const std::string &message)
{
	if (!condition)
		throw std::runtime_error(message);
}

void RequireSave(const fs::path &path, const std::vector<std::pair<std::string, int>> &markers)
{
	std::ifstream input(path);
	Require(static_cast<bool>(input), "Expected Orbiter scenario save: " + path.string());
	const std::string contents((std::istreambuf_iterator<char>(input)), std::istreambuf_iterator<char>());
	for (const auto &[role, request] : markers) {
		const std::string marker = "QSVSpec_" + role + " " + std::to_string(request);
		Require(contents.find(marker) != std::string::npos,
			"Scenario save does not contain current request marker '" + marker + "': " + path.string());
	}
}

std::string DefaultName(int request)
{
	std::ostringstream name;
	name << "Issue36 " << (request < 10 ? "000" : "00") << request << ".scn";
	return name.str();
}

void CheckMixed(const fs::path &scenarioDir, const fs::path &logPath, const std::string &observerOrder)
{
	const auto callbacks = ReadCallbacks(logPath);
	const std::vector<std::string> expectedOrder = observerOrder == "first"
		? std::vector<std::string>{"Observer", "A", "B"}
		: std::vector<std::string>{"A", "B", "Observer"};
	Require(callbacks.size() == 3, "Mixed case must dispatch one callback to each of three plugins");
	for (size_t i = 0; i < callbacks.size(); ++i) {
		Require(callbacks[i].role == expectedOrder[i], "Mixed case callback order differs from loaded module order");
		Require(callbacks[i].request == 1 && callbacks[i].proposedName == "Quicksave\\Issue36 0001",
			"Mixed case callbacks did not share the first proposed filename exactly once");
		Require(callbacks[i].skipDefault == (callbacks[i].role != "Observer"),
			"Mixed case plugin returned the wrong default-save decision");
		Require(callbacks[i].wroteCopy == (callbacks[i].role == "A" || callbacks[i].role == "B"),
			"Mixed case plugin copy result was not recorded");
	}
	RequireSave(scenarioDir / "QuicksaveSpec" / ("Case1-A_" + DefaultName(1)), {{"A", 1}});
	RequireSave(scenarioDir / "QuicksaveSpec" / ("Case1-B_" + DefaultName(1)), {{"B", 1}});
	Require(!fs::exists(scenarioDir / "Quicksave" / DefaultName(1)),
		"Orbiter wrote the default Quicksave despite callbacks requesting suppression");
}

void CheckCopy(const fs::path &scenarioDir, const fs::path &logPath)
{
	const auto callbacks = ReadCallbacks(logPath);
	Require(callbacks.size() == 2, "Copy case must call both loaded plugins once");
	for (const auto &callback : callbacks) {
		Require(callback.request == 1 && callback.proposedName == "Quicksave\\Issue36 0001",
			"Copy case callbacks did not share the first proposed filename");
		Require(!callback.skipDefault, "Copy case plugin unexpectedly suppressed Orbiter's default save");
		Require(callback.wroteCopy == (callback.role == "Copy"), "Unexpected copy result in copy case");
	}
	RequireSave(scenarioDir / "QuicksaveSpec" / ("Case2-copy_" + DefaultName(1)), {{"Copy", 1}});
	RequireSave(scenarioDir / "Quicksave" / DefaultName(1), {{"Copy", 1}, {"Observer", 1}});
}

void CheckSequence(const fs::path &scenarioDir, const fs::path &logPath)
{
	const auto callbacks = ReadCallbacks(logPath);
	Require(callbacks.size() == 5, "Sequence case must dispatch exactly five requests");
	for (size_t i = 0; i < callbacks.size(); ++i) {
		const int request = static_cast<int>(i + 1);
		const bool suppress = request <= 2 || request == 4;
		const bool wroteCopy = request <= 2 || request == 4;
		Require(callbacks[i].role == "Sequence" && callbacks[i].request == request,
			"Sequence callback identity or order is incorrect");
		Require(callbacks[i].proposedName == "Quicksave\\Issue36 " + std::string(request < 10 ? "000" : "00") + std::to_string(request),
			"Quicksave request counter did not advance once per request");
		Require(callbacks[i].skipDefault == suppress && callbacks[i].wroteCopy == wroteCopy,
			"Sequence callback returned or saved incorrectly for request " + std::to_string(request));
	}
	for (int request = 1; request <= 3; ++request)
		RequireSave(scenarioDir / "Quicksave" / DefaultName(request), {{"Sequence", request}});
	Require(!fs::exists(scenarioDir / "Quicksave" / DefaultName(4)),
		"Fourth handled request unexpectedly produced a default Quicksave");
	RequireSave(scenarioDir / "QuicksaveSpec" / ("Case3-fourth_Issue36 0004.scn"), {{"Sequence", 4}});
	RequireSave(scenarioDir / "Quicksave" / DefaultName(5), {{"Sequence", 5}});
}

int main(int argc, char **argv)
{
	if (argc < 4 || argc > 5) {
		std::cerr << "Usage: Quicksave.SpecCheck <mixed|copy|sequence> <scenario-directory> <callback-log> [first|last]\n";
		return 2;
	}
	try {
		const std::string testCase = argv[1];
		const fs::path scenarioDir = argv[2];
		const fs::path logPath = argv[3];
		if (testCase == "mixed") {
			Require(argc == 5, "Mixed case requires observer order: first or last");
			CheckMixed(scenarioDir, logPath, argv[4]);
		} else if (testCase == "copy") {
			CheckCopy(scenarioDir, logPath);
		} else if (testCase == "sequence") {
			CheckSequence(scenarioDir, logPath);
		} else {
			throw std::runtime_error("Unknown case: " + testCase);
		}
		std::cout << "Quicksave " << testCase << " executable spec passed.\n";
		return 0;
	} catch (const std::exception &error) {
		std::cerr << "Quicksave spec failed: " << error.what() << '\n';
		return 1;
	}
}
