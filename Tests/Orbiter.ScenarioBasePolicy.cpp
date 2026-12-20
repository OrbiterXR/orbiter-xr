// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

#include "Vessel.h"
#include "catch2/catch_all.hpp"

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
