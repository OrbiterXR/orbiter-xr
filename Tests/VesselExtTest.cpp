// Test vessel for the VESSELEXT callback registration, driven by
// Scenario.VesselExt. It checks which callbacks reach it and writes one success
// line to Orbiter.log, or one line per failed expectation.

#define ORBITER_MODULE
#include "orbitersdk.h"

#include <cstdio>
#include <cstring>

namespace {

constexpr int PreStepCalls = 3;  // PreStep unregisters itself after this many
constexpr int SaveStep = 5;      // PostStep which requests a scenario save
constexpr int CheckStep = 10;    // PostStep which evaluates the results
constexpr int StateValue = 42;   // round trip through the scenario file
constexpr int GenericValue = 1234;

class VesselExtTest: public VESSELEXT {
public:
	VesselExtTest (OBJHANDLE hVessel, int fmodel): VESSELEXT (hVessel, fmodel)
	{
		Expect (Version () == 4, "version is 4");
		Expect (Register<clbk::SetClassCaps, &VesselExtTest::SetClassCaps> (), "register SetClassCaps");
		Expect (Register<clbk::LoadStateEx, &VesselExtTest::LoadStateEx> (), "register LoadStateEx");
		Expect (Register<clbk::SaveState, &VesselExtTest::SaveState> (), "register SaveState");
		Expect (Register<clbk::PostCreation, &VesselExtTest::PostCreation> (), "register PostCreation");
		Expect (Register<clbk::PreStep, &VesselExtTest::PreStep> (), "register PreStep");
		Expect (Register<clbk::Generic> (&Generic, this), "register free function");

		// An add-on built with a newer SDK must be told, not crashed
		Expect (!CallbackSupported (100000), "unknown id unsupported");
		Expect (!RegisterCallback (100000, reinterpret_cast<VesselCallbackFn>(&Generic), this), "unknown id rejected");
		Expect (!RegisterCallback (clbk::Generic::Id, nullptr, this), "null function rejected");
	}

	void SetClassCaps (FILEHANDLE cfg)
	{
		++nSetClassCaps;
		SetSize (5.0);
		SetEmptyMass (1000.0);
	}

	void LoadStateEx (FILEHANDLE scn, void *status)
	{
		++nLoadState;
		Expect (nSetClassCaps == 1, "SetClassCaps before LoadStateEx");
		char *line;
		while (oapiReadScenario_nextline (scn, line)) {
			if (!_strnicmp (line, "VESSELEXTTEST", 13))
				sscanf (line+13, "%d", &loadedValue);
			else
				ParseScenarioLineEx (line, status);
		}
	}

	void SaveState (FILEHANDLE scn)
	{
		++nSaveState;
		VESSEL2::clbkSaveState (scn);
		char item[] = "VESSELEXTTEST";
		oapiWriteScenario_int (scn, item, StateValue);
	}

	void PostCreation ()
	{
		++nPostCreation;
		Expect (nLoadState == 1, "LoadStateEx before PostCreation");
		// Registration from inside another callback
		Expect (Register<clbk::PostStep, &VesselExtTest::PostStep> (), "late registration");
	}

	void PreStep (double simt, double simdt, double mjd)
	{
		Expect (nPostCreation == 1, "PostCreation before PreStep");
		if (++nPreStep == PreStepCalls)
			Expect (Unregister<clbk::PreStep> (), "unregister PreStep");
	}

	void PostStep (double simt, double simdt, double mjd)
	{
		++nPostStep;
		if (nPostStep == SaveStep) {
			// The save and the checks below only happen if the bindings survive
			TrySecondaryInstance ();
			Expect (oapiSaveScenario ("VesselExtTest_saved", "saved by VesselExtTest"), "save scenario");
		}
		else if (nPostStep == CheckStep)
			Check ();
	}

private:
	static int Generic (void *context, int msgid, int prm, void *)
	{
		return msgid == 1 && prm == 2 ? static_cast<VesselExtTest*>(context)->genericValue : -1;
	}

	// Another interface instance for this vessel must not be able to rebind its
	// callbacks: the slots would keep a pointer to the temporary
	void TrySecondaryInstance ()
	{
		VESSELEXT secondary (GetHandle (), GetFlightModel ());
		Expect (!secondary.Register<clbk::Generic> (&Generic, &secondary), "secondary instance cannot register");
		Expect (!secondary.Register<clbk::PostStep> ([](void *, double, double, double) {}, &secondary), "secondary instance cannot replace PostStep");
		Expect (!secondary.Unregister<clbk::PostStep> (), "secondary instance cannot unregister PostStep");
		Expect (!secondary.Unregister<clbk::SaveState> (), "secondary instance cannot unregister SaveState");
	}

	void Check ()
	{
		Expect (nSetClassCaps == 1, "SetClassCaps called once");
		Expect (nLoadState == 1, "LoadStateEx called once");
		Expect (loadedValue == StateValue, "value read from the scenario");
		Expect (nPostCreation == 1, "PostCreation called once");
		Expect (nPreStep == PreStepCalls, "PreStep silent after unregistering");
		Expect (nSaveState == 1, "SaveState called once");

		// A plugin reaches the registered callback through the older interface
		VESSEL3 *v3 = this;
		Expect (v3->clbkGeneric (1, 2, nullptr) == GenericValue, "virtual call reaches the registration");
		Expect (Unregister<clbk::Generic> (), "unregister Generic");
		Expect (v3->clbkGeneric (1, 2, nullptr) == 0, "unregistering restores the default");

		if (!nFailed) {
			char line[] = "VesselExtTest: all callbacks passed";
			oapiWriteLog (line);
		}
	}

	void Expect (bool ok, const char *what)
	{
		if (ok) return;
		++nFailed;
		char line[256];
		snprintf (line, sizeof(line), "VesselExtTest: FAILED: %s", what);
		oapiWriteLog (line);
	}

	int nSetClassCaps = 0;
	int nLoadState = 0;
	int nSaveState = 0;
	int nPostCreation = 0;
	int nPreStep = 0;
	int nPostStep = 0;
	int nFailed = 0;
	int loadedValue = 0;
	int genericValue = GenericValue;
};

} // namespace

DLLCLBK VESSEL *ovcInit (OBJHANDLE hVessel, int fmodel)
{
	return new VesselExtTest (hVessel, fmodel);
}

DLLCLBK void ovcExit (VESSEL *vessel)
{
	delete static_cast<VesselExtTest*>(vessel);
}
