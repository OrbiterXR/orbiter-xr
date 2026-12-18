// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

#pragma once

#include <cmath>
#include <cstdio>

namespace scenario_base_policy {

inline void BeginLandedPosition(double &longitude, double &latitude)
{
	longitude = latitude = 0;
}

// Keep the previous position if the scenario supplies an incomplete pair.
inline bool ReadPosition(const char *text, double &longitude, double &latitude)
{
	double lng, lat;
	if (std::sscanf(text, "%lf%lf", &lng, &lat) != 2 ||
		!std::isfinite(lng) || !std::isfinite(lat))
		return false;
	longitude = lng;
	latitude = lat;
	return true;
}

inline bool SameBody(const void *baseBody, const void *landedBody)
{
	return baseBody && landedBody && baseBody == landedBody;
}

inline void ClearMissingBase(void *&base, int &port)
{
	base = nullptr;
	port = -1;
}

inline bool UseDefaultPosition(bool positionSeen, double &longitude, double &latitude)
{
	if (positionSeen) return false;
	longitude = latitude = 0;
	return true;
}

}
