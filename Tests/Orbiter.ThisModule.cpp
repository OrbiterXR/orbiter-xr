// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

#include <catch2/catch_test_macros.hpp>
#include "ThisModule.h"

__declspec(dllimport) HINSTANCE FixtureThisModule ();

TEST_CASE("ThisModule names the exe for code in the exe", "[thismodule]")
{
	REQUIRE(orbiter::ThisModule() == GetModuleHandle(NULL));
}

TEST_CASE("ThisModule names the DLL for code in a DLL", "[thismodule]")
{
	HMODULE fixture = GetModuleHandle("ThisModuleFixture.dll");
	REQUIRE(fixture != NULL);
	REQUIRE(FixtureThisModule() == fixture);
	REQUIRE(FixtureThisModule() != GetModuleHandle(NULL));
}
