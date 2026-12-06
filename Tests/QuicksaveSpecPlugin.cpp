// Copyright (c) 2026 Douglas Beachy
// Licensed under the MIT License

#define ORBITER_MODULE
#include "orbitersdk.h"

#include <cstring>
#include <fstream>
#include <string>

#ifndef QUICKSAVE_SPEC_ROLE
#error QUICKSAVE_SPEC_ROLE must identify this fixture plugin
#endif

namespace {

const char *Role = QUICKSAVE_SPEC_ROLE;
int requestNumber = 0;

std::string ScenarioStem(const char *proposedName)
{
	const char *separator = strrchr(proposedName, '\\');
	return separator ? separator + 1 : proposedName;
}

void Record(const char *proposedName, bool wroteCopy, bool result)
{
	std::ofstream log("Scenarios\\QuicksaveSpec\\callbacks.csv", std::ios::app);
	log << Role << ',' << requestNumber << ',' << proposedName << ','
		<< (wroteCopy ? 1 : 0) << ',' << (result ? 1 : 0) << '\n';
}

bool SaveCopy(const char *relativeName)
{
	char description[] = "Quicksave hook executable specification";
	return oapiSaveScenario(relativeName, description);
}

}

DLLCLBK bool opcQuicksave(const char *proposedScenarioName)
{
	++requestNumber;
	const std::string stem = ScenarioStem(proposedScenarioName);
	bool wroteCopy = false;
	bool skipDefault = false;

	if (strcmp(Role, "A") == 0 || strcmp(Role, "B") == 0) {
		const std::string copyName = std::string("QuicksaveSpec\\Case1-") + Role + "_" + stem;
		wroteCopy = SaveCopy(copyName.c_str());
		skipDefault = true;
	} else if (strcmp(Role, "Copy") == 0) {
		const std::string copyName = std::string("QuicksaveSpec\\Case2-copy_") + stem;
		wroteCopy = SaveCopy(copyName.c_str());
	} else if (strcmp(Role, "Sequence") == 0) {
		if (requestNumber <= 2) {
			wroteCopy = SaveCopy(proposedScenarioName);
			skipDefault = true;
		} else if (requestNumber == 4) {
			const std::string copyName = std::string("QuicksaveSpec\\Case3-fourth_") + stem;
			wroteCopy = SaveCopy(copyName.c_str());
			skipDefault = true;
		}
	}

	Record(proposedScenarioName, wroteCopy, skipDefault);
	return skipDefault;
}

DLLCLBK void opcSaveState(FILEHANDLE scenario)
{
	std::string item = std::string("QSVSpec_") + Role;
	char *itemName = item.data();
	oapiWriteScenario_int(scenario, itemName, requestNumber);
}
