// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

#include "ScenarioBasePolicy.h"
#include "catch2/catch_all.hpp"

TEST_CASE("Only matching non-null bodies may share a saved base", "[scenario][base]")
{
	int earth, moon;
	CHECK(scenario_base_policy::SameBody(&earth, &earth));
	CHECK_FALSE(scenario_base_policy::SameBody(&moon, &earth));
	CHECK_FALSE(scenario_base_policy::SameBody(nullptr, nullptr));
}

TEST_CASE("Missing scenario base clears the pad assignment", "[scenario][base]")
{
	int body;
	void *base = &body;
	int port = 4;
	scenario_base_policy::ClearMissingBase(base, port);
	CHECK(base == nullptr);
	CHECK(port == -1);
}

TEST_CASE("Only absent positions default to zero", "[scenario][base]")
{
	double lng = 1, lat = 2;
	CHECK(scenario_base_policy::UseDefaultPosition(false, lng, lat));
	CHECK(lng == 0);
	CHECK(lat == 0);
	lng = -80.7;
	lat = 28.6;
	CHECK_FALSE(scenario_base_policy::UseDefaultPosition(true, lng, lat));
	CHECK(lng == -80.7);
	CHECK(lat == 28.6);
	lng = lat = 0;
	CHECK_FALSE(scenario_base_policy::UseDefaultPosition(true, lng, lat));
}
