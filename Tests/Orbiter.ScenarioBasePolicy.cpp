// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

#include "Vessel.h"
#include "Base.h"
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

TEST_CASE("Landed position starts at zero", "[scenario][base]")
{
	double lng = 1, lat = 2;
	scenario_base_policy::ResetLandedPosition(lng, lat);
	CHECK(lng == 0);
	CHECK(lat == 0);
}

TEST_CASE("Position requires a complete finite pair", "[scenario][base]")
{
	double lng = 1, lat = 2;
	CHECK_FALSE(scenario_base_policy::ReadPosition("12", lng, lat));
	CHECK(lng == 1);
	CHECK(lat == 2);
	CHECK_FALSE(scenario_base_policy::ReadPosition("nan 3", lng, lat));
	CHECK(lng == 1);
	CHECK(lat == 2);
	CHECK(scenario_base_policy::ReadPosition("-80.7 28.6", lng, lat));
	CHECK(lng == -80.7);
	CHECK(lat == 28.6);
	CHECK_FALSE(scenario_base_policy::ReadPosition("4", lng, lat));
	CHECK(lng == -80.7);
	CHECK(lat == 28.6);
	CHECK(scenario_base_policy::ReadPosition("0 0", lng, lat));
	CHECK(lng == 0);
	CHECK(lat == 0);
}
