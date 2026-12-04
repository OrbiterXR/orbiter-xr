// Copyright (c) 2026 Douglas Beachy and contributors
// Licensed under the MIT License

// Crash tests for XRSound's config file parser (Sound/XRSound/src/Utils/ConfigFileParser.cpp)

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>

#include "ConfigFileParser.h"

#undef min
#undef max

#include "catch2/catch_all.hpp"

namespace fs = std::filesystem;

class TestParser : public ConfigFileParser
{
public:
	TestParser(const char *pCfg, const char *pLog) : ConfigFileParser(pCfg, pLog) {}
	using ConfigFileParser::ValidateDouble;
	std::vector<std::string> names;

protected:
	bool ParseLine(const char *pSection, const char *pName, const char *pValue, const bool bParsingOverrideFile) override
	{
		names.push_back(pName);
		return true;
	}
};

static std::string ReadFile(const fs::path &path)
{
	std::ifstream in(path);
	return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

TEST_CASE("TrimString strips surrounding whitespace in place", "[xrsound]")
{
	// Leading whitespace makes TrimString shift the text left within its own buffer
	char padded[] = "  \t value with spaces \t ";
	ConfigFileParser::TrimString(padded);
	CHECK(std::string(padded) == "value with spaces");

	char blank[] = " \t ";
	ConfigFileParser::TrimString(blank);
	CHECK(std::string(blank).empty());
}

TEST_CASE("ParseFailed keeps a default-file error through an override and clears it on the next default parse", "[xrsound]")
{
	const auto prefix = "XRSound.Config.cycle-" + std::to_string(GetCurrentProcessId());
	const auto defaultFile = fs::temp_directory_path() / (prefix + ".cfg");
	const auto overrideFile = fs::temp_directory_path() / (prefix + ".override.cfg");
	std::ofstream(defaultFile) << "[SECTION]\nmissing equals sign\n";
	std::ofstream(overrideFile) << "[SECTION]\nGood = 1\n";

	TestParser parser(defaultFile.string().c_str(), nullptr);
	CHECK_FALSE(parser.ParseFile());
	CHECK(parser.ParseFailed());

	CHECK(parser.ParseFile(overrideFile.string().c_str()));
	CHECK(parser.ParseFailed());

	std::ofstream(defaultFile) << "[SECTION]\nGood = 2\n";
	CHECK(parser.ParseFile());
	CHECK_FALSE(parser.ParseFailed());

	fs::remove(defaultFile);
	fs::remove(overrideFile);
}

TEST_CASE("Long config diagnostics are logged in full", "[xrsound]")
{
	const fs::path cfg = fs::temp_directory_path() / "XRSound.Config.test.cfg";
	const fs::path log = fs::temp_directory_path() / "XRSound.Config.test.log";
	std::error_code ec;
	fs::remove(log, ec);
	const std::string malformedLine = "LongLine" + std::string(600, 'x') + "END";
	const std::string longPrefix = "parser-" + std::string(500, 'p') + "-end";
	{
		std::ofstream out(cfg);
		out << "[SECTION]\n";
		out << malformedLine << "\n";                                             // no '='
		out << std::string(MAX_NAME_LENGTH, 'n') << " =1\n";                     // name one too long for its buffer
		out << "Value=" << std::string(MAX_VALUE_LENGTH, 'v') << "\n";           // value one too long for its buffer
		out << "Good = 1\n";
	}
	{
		TestParser parser(cfg.string().c_str(), log.string().c_str());
		parser.SetLogPrefix(longPrefix.c_str());
		CHECK_FALSE(parser.ParseFile());
		CHECK(parser.names == std::vector<std::string>{ "Good" });

		CHECK_FALSE(parser.ValidateDouble(1e300, 0.02, 1.0));
	}

	const std::string text = ReadFile(log);
	const std::string expectedMissingEquals = "[" + longPrefix + "] Error parsing line #2 of file '" + cfg.string()
		+ "': missing '=' character.  Line='" + malformedLine + "'";
	const size_t missingEqualsPos = text.find(expectedMissingEquals);
	CHECK(missingEqualsPos != std::string::npos);
	if (missingEqualsPos != std::string::npos)
	{
		const size_t lineEnd = missingEqualsPos + expectedMissingEquals.size();
		CHECK(lineEnd < text.size());
		if (lineEnd < text.size()) CHECK(text[lineEnd] == '\n');
	}
	CHECK(text.find("name parameter too long") != std::string::npos);
	CHECK(text.find("value parameter too long") != std::string::npos);
	CHECK(text.find("Double value '1000000") != std::string::npos);

	fs::remove(cfg, ec);
	fs::remove(log, ec);
}
