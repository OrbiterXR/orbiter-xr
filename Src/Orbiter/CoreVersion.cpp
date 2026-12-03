// Copyright (c) 2026 Douglas Beachy
// SPDX-License-Identifier: MIT

#include "CoreVersion.h"
#include "CoreVersion.generated.h"
#include "ReleaseVersion.h"

const char* orbiter::CoreDisplayName()
{
	return ORBITER_DISPLAY_NAME;
}

const char* orbiter::CoreBuildDescription()
{
	return ORBITER_BUILD_DESCRIPTION;
}

int orbiter::CoreNumericVersion()
{
	return ORBITER_NUMERIC_VERSION;
}
