// Copyright (c) 2026 Douglas Beachy
// Licensed under the MIT License

// Crash tests for Orbiter's log writer (Src/Orbiter/Log.cpp)

#include <direct.h>
#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <vector>
#include <process.h>

#include "Log.h"
#include "TimeData.h"

#undef min
#undef max

#include "catch2/catch_all.hpp"

// Log.cpp refers to these Orbiter globals
char DBG_MSG[256];
TimeData td;

namespace fs = std::filesystem;

static std::vector<std::string> s_console;

static void CaptureConsole(const char *msg)
{
	s_console.push_back(msg);
}

static std::string ReadLog(const fs::path &path)
{
	std::ifstream in(path);
	return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

// Prefix a path for Win32 long-path access, including UNC paths such as a networked temp folder.
static std::wstring ExtendedPath(const fs::path &path)
{
	const std::wstring p = path.wstring();
	if (p.rfind(L"\\\\?\\", 0) == 0)
		return p;
	if (p.rfind(L"\\\\", 0) == 0)
		return L"\\\\?\\UNC\\" + p.substr(2);
	return L"\\\\?\\" + p;
}

class ScopedLog
{
public:
	ScopedLog()
	{
		m_oldCwd.reset(_getcwd(nullptr, 0));
		static int counter = 0;
		m_root = fs::temp_directory_path() / ("Orbiter.Log.long-" + std::to_string(_getpid()) + "-" + std::to_string(++counter));
		fs::create_directories(m_root);
		m_log = m_root / "test.log";
		InitLog(m_log.string().c_str(), false);
		s_console.clear();
		SetLogOutFunc(&CaptureConsole);
	}

	~ScopedLog()
	{
		SetLogOutFunc(nullptr);
		SetLogVerbosity(false);
		if (m_oldCwd) _chdir(m_oldCwd.get());
		std::error_code ec;
		fs::remove_all(fs::path(ExtendedPath(m_root)), ec);
	}

	fs::path LogPath() const { return m_log; }
	fs::path Root() const { return m_root; }

private:
	struct FreeDeleter { void operator()(char *p) const { free(p); } };
	std::unique_ptr<char, FreeDeleter> m_oldCwd;
	fs::path m_root;
	fs::path m_log;
};

TEST_CASE("Text with printf codes is logged literally", "[log]")
{
	const fs::path path = fs::temp_directory_path() / "Orbiter.Log.test.log";
	InitLog(path.string().c_str(), false);

	char name[] = "Sound\\bad%s%n.wav";
	LogOut(name);
	LogOut_Error("func", "file.cpp", 1, name);
	LogOut_Warning("func", "file.cpp", 1, name);
	SetLogVerbosity(true);
	LogOutFine(name);
	SetLogVerbosity(false);
	LogOut("module %s, API %06d", "XRSound", 241030);   // with arguments it is still a format

	SetLastError(ERROR_BAD_EXE_FORMAT);   // the system text contains "%1"
	LogOut_LastError("func", "file.cpp", 1);
	SetLastError(0x20000001);             // no system text for this code
	LogOut_LastError("func", "file.cpp", 2);

	char cwd[512];
	REQUIRE(_getcwd(cwd, 512));
	REQUIRE(_chdir(fs::temp_directory_path().string().c_str()) == 0);
	CHECKCWD(cwd, "Modules\\bad%s%n.dll");
	char now[512];
	REQUIRE(_getcwd(now, 512));
	CHECK(std::string(now) == cwd);

	const std::string text = ReadLog(path);
	size_t count = 0;
	for (size_t pos = text.find(name); pos != std::string::npos; pos = text.find(name, pos + 1)) count++;
	CHECK(count == 4);
	CHECK(text.find("module XRSound, API 241030") != std::string::npos);
	CHECK(text.find("%1") != std::string::npos);
	CHECK(text.find("Unknown error") != std::string::npos);
	CHECK(text.find("CWD modified by module Modules\\bad%s%n.dll - Fixing.") != std::string::npos);

	std::error_code ec;
	fs::remove(path, ec);
}

TEST_CASE("Logging still works when the log file can't be opened", "[log]")
{
	const fs::path path = fs::temp_directory_path() / "Orbiter.Log.missing-folder" / "Orbiter.log";
	InitLog(path.string().c_str(), false);
	s_console.clear();
	SetLogOutFunc(&CaptureConsole);
	SetLogVerbosity(true);

	LogOut("line %d", 1);
	LogOutFine("line %d", 2);

	SetLogVerbosity(false);
	SetLogOutFunc(nullptr);
	CHECK_FALSE(fs::exists(path));
	REQUIRE(s_console.size() == 2);
	CHECK(s_console[0] == "line 1");
	CHECK(s_console[1] == "line 2");
}

TEST_CASE("Long normal and fine messages reach the file and console in full", "[log]")
{
	ScopedLog log;
	const std::string prefix(1200, 'n');
	const std::string suffix(1000, 'f');
	const std::string expected = prefix + ":0042:3.25%:" + suffix;
	LogOut("%s:%04d:%.2f%%:%s", prefix.c_str(), 42, 3.25, suffix.c_str());
	SetLogVerbosity(true);
	LogOutFine("%s:%04d:%.2f%%:%s", prefix.c_str(), 42, 3.25, suffix.c_str());

	const std::string contents = ReadLog(log.LogPath());
	CHECK(contents.find(expected) != std::string::npos);
	CHECK(contents.find(expected, contents.find(expected) + expected.size()) != std::string::npos);
	REQUIRE(s_console.size() == 2);
	CHECK(s_console[0] == expected);
	CHECK(s_console[1] == expected);
}

TEST_CASE("DirectX error locations preserve long function and file names", "[log]")
{
	ScopedLog log;
	const std::string function = "Function" + std::string(300, 'f');
	const std::string file = "C:\\" + std::string(300, 'd') + "\\100%s.cpp";
	const std::string dd = ">>> [" + function + " | " + file + " | 19]";
	const std::string di = ">>> [" + function + " | " + file + " | 20]";
	LogOut_DDErr(E_FAIL, function.c_str(), file.c_str(), 19);
	LogOut_DIErr(E_FAIL, function.c_str(), file.c_str(), 20);

	const std::string contents = ReadLog(log.LogPath());
	CHECK(contents.find(dd) != std::string::npos);
	CHECK(contents.find(di) != std::string::npos);
	CHECK(std::find(s_console.begin(), s_console.end(), dd) != s_console.end());
	CHECK(std::find(s_console.begin(), s_console.end(), di) != s_console.end());
}

TEST_CASE("A 258-character log path is opened and written", "[log]")
{
	ScopedLog log;
	const std::string prefix = log.Root().string() + "\\";
	if (prefix.size() >= 258)
		SKIP("The temporary directory is too long to contain a 258-character log path.");
	const fs::path path = log.Root() / std::string(258 - prefix.size(), 'n');
	REQUIRE(path.string().size() == 258);
	InitLog(path.string().c_str(), false);
	LogOut("first long filename write");
	LogOut("second long filename write");
	const std::string contents = ReadLog(path);
	CHECK(contents.find("first long filename write") != std::string::npos);
	CHECK(contents.find("second long filename write") != std::string::npos);
}

TEST_CASE("CHECKCWD restores an actual working directory longer than 512 characters", "[log]")
{
	ScopedLog log;
	char *savedCwd = _getcwd(nullptr, 0);
	REQUIRE(savedCwd != nullptr);
	const std::string original(savedCwd);
	free(savedCwd);
	fs::path longDir = log.Root();
	for (int i = 0; longDir.string().size() <= 540; ++i) {
		const std::string component = "dir" + std::to_string(i) + std::string(35, 'x');
		longDir /= component;
	}
	const std::wstring extended = ExtendedPath(longDir);
	fs::create_directories(fs::path(extended));
	SetLastError(ERROR_SUCCESS);
	const BOOL changed = SetCurrentDirectoryW(extended.c_str());
	const DWORD changeError = GetLastError();
	INFO("SetCurrentDirectoryW error: " << changeError << ", path length: " << longDir.wstring().size());
	if (!changed && changeError == ERROR_FILENAME_EXCED_RANGE) {
		DWORD enabled = 0;
		DWORD size = sizeof(enabled);
		const LSTATUS status = RegGetValueW(HKEY_LOCAL_MACHINE, L"SYSTEM\\CurrentControlSet\\Control\\FileSystem",
			L"LongPathsEnabled", RRF_RT_REG_DWORD, nullptr, &enabled, &size);
		if (status != ERROR_SUCCESS || enabled == 0)
			SKIP("This Windows installation has long paths disabled, or the setting could not be read.");
	}
	REQUIRE(changed);
	char *before = _getcwd(nullptr, 0);
	REQUIRE(before != nullptr);
	CHECK(std::string(before).size() > 512);
	free(before);
	CHECKCWD(original.c_str(), "Modules\\bad%s%n.dll");
	char *after = _getcwd(nullptr, 0);
	REQUIRE(after != nullptr);
	CHECK(std::string(after) == original);
	free(after);
	CHECK(ReadLog(log.LogPath()).find("CWD modified by module Modules\\bad%s%n.dll - Fixing.") != std::string::npos);
}

TEST_CASE("CHECKCWD does nothing when the expected working directory is unknown", "[log]")
{
	ScopedLog log;
	char *savedCwd = _getcwd(nullptr, 0);
	REQUIRE(savedCwd != nullptr);
	const std::string original(savedCwd);
	free(savedCwd);
	CHECKCWD("", "Modules\\unknown.dll");
	char *after = _getcwd(nullptr, 0);
	REQUIRE(after != nullptr);
	CHECK(std::string(after) == original);
	free(after);
	CHECK(ReadLog(log.LogPath()).find("CWD modified by module") == std::string::npos);
}
