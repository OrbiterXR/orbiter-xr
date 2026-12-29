// Test vessel for the optional callback registration of VESSEL2-VESSEL4 vessels
// (VesselCallbackAPI.h), driven by Scenario.VesselLegacyCallbacks. It writes one
// success line to Orbiter.log, or one line per failed expectation.
//
// Vessel.LegacyCallbackImports checks that this module imports none of the
// registration entry points, so do not use VESSELEXT here.

#define ORBITER_MODULE
#include "Orbitersdk.h"
#include "VesselCallbackAPI.h"

#include <cstdio>
#include <cstring>

namespace {

constexpr int PreStepCalls = 3;  // registered PreStep unregisters itself after this many
constexpr int SaveStep = 5;      // PostStep which requests a scenario save
constexpr int CheckStep = 10;    // PostStep which evaluates the results
constexpr int StateValue = 42;   // round trip through the scenario file

// Stands for a callback of a newer SDK
struct FutureCallback { static constexpr int Id = 100000; using Signature = void (); };

// A base class unrelated to the vessel interface
struct PostCreationCounter {
	void PostCreation () { ++nPostCreation; }
	int nPostCreation = 0;
};

class VesselLegacyCallbackTest: public VESSEL4, public PostCreationCounter {
public:
	VesselLegacyCallbackTest (OBJHANDLE hVessel, int fmodel): VESSEL4 (hVessel, fmodel)
	{
		Expect (vesselcallback::Supported<clbk::PreStep> (), "known id supported");
		Expect (!vesselcallback::Supported<FutureCallback> (), "unknown id unsupported");
		// The core binds the virtuals after ovcInit and would drop this silently
		Expect (!vesselcallback::Register<clbk::PreStep, &VesselLegacyCallbackTest::PreStep> (this), "too early in the constructor");
	}

	// Overridden virtuals, as an add-on has them for an Orbiter without registration

	void clbkSetClassCaps (FILEHANDLE cfg) override
	{
		++nSetClassCaps;
		SetSize (5.0);
		SetEmptyMass (1000.0);

		Expect (vesselcallback::Register<clbk::LoadStateEx, &VesselLegacyCallbackTest::LoadStateEx> (this), "register LoadStateEx");
		Expect (vesselcallback::Register<clbk::SaveState> (this, &SaveState, this), "register free function");
		Expect (vesselcallback::Register<clbk::PostCreation, &VesselLegacyCallbackTest::PostCreation> (this), "register method of another base");
		Expect (vesselcallback::Register<clbk::PreStep, &VesselLegacyCallbackTest::PreStep> (this), "register PreStep");

		auto future = [](void *) {};
		Expect (!vesselcallback::Register<FutureCallback> (this, future, nullptr), "unknown id rejected");
		Expect (!vesselcallback::Unregister<FutureCallback> (this), "unknown id not unregistered");
		Expect (!vesselcallback::Register<clbk::PreStep> (this, nullptr, nullptr), "null function rejected");
		Expect (!vesselcallback::Register<clbk::PreStep> (nullptr, [](void *, double, double, double) {}, nullptr), "null vessel rejected");
	}

	void clbkLoadStateEx (FILEHANDLE scn, void *status) override
	{
		++nVirtualReplaced;
		VESSEL4::clbkLoadStateEx (scn, status);
	}

	void clbkSaveState (FILEHANDLE scn) override
	{
		++nVirtualReplaced;
		VESSEL4::clbkSaveState (scn);
	}

	void clbkPostCreation () override { ++nVirtualReplaced; }

	void clbkPreStep (double simt, double simdt, double mjd) override
	{
		Expect (nPreStep == PreStepCalls, "virtual PreStep only after unregistering");
		++nVirtualPreStep;
	}

	// Never registered, so the core must keep calling the virtual
	void clbkPostStep (double simt, double simdt, double mjd) override
	{
		++nPostStep;
		if (nPostStep == SaveStep) {
			TrySecondaryInstance ();
			char name[] = "VesselLegacyCallbackTest_saved", desc[] = "saved by VesselLegacyCallbackTest";
			Expect (oapiSaveScenario (name, desc), "save scenario");
		}
		else if (nPostStep == CheckStep)
			Check ();
	}

private:
	void LoadStateEx (FILEHANDLE scn, void *status)
	{
		++nLoadState;
		char *line;
		while (oapiReadScenario_nextline (scn, line)) {
			if (!_strnicmp (line, "VESSELLEGACYTEST", 16))
				sscanf (line+16, "%d", &loadedValue);
			else
				ParseScenarioLineEx (line, status);
		}
	}

	static void SaveState (void *context, FILEHANDLE scn)
	{
		auto *self = static_cast<VesselLegacyCallbackTest*>(context);
		++self->nSaveState;
		self->VESSEL4::clbkSaveState (scn);
		char item[] = "VESSELLEGACYTEST";
		oapiWriteScenario_int (scn, item, StateValue);
	}

	void PreStep (double simt, double simdt, double mjd)
	{
		if (++nPreStep == PreStepCalls)
			Expect (vesselcallback::Unregister<clbk::PreStep> (this), "unregister PreStep");
	}

	// The slots would keep a pointer to the temporary
	void TrySecondaryInstance ()
	{
		VESSEL4 secondary (GetHandle (), GetFlightModel ());
		Expect (!vesselcallback::Register<clbk::PostStep> (&secondary, [](void *, double, double, double) {}, &secondary), "secondary instance cannot register");
		Expect (!vesselcallback::Unregister<clbk::SaveState> (&secondary), "secondary instance cannot unregister");
	}

	void Check ()
	{
		Expect (nSetClassCaps == 1, "virtual SetClassCaps called once");
		Expect (nLoadState == 1, "registered LoadStateEx called once");
		Expect (loadedValue == StateValue, "value read from the scenario");
		Expect (nPostCreation == 1, "registered PostCreation called once");
		Expect (nSaveState == 1, "registered SaveState called once");
		Expect (nVirtualReplaced == 0, "virtuals of registered callbacks not called");
		Expect (nPreStep == PreStepCalls, "registered PreStep silent after unregistering");
		Expect (nVirtualPreStep > 0, "unregistering restores the virtual PreStep");

		if (!nFailed) {
			char line[] = "VesselLegacyCallbackTest: all callbacks passed";
			oapiWriteLog (line);
		}
	}

	void Expect (bool ok, const char *what)
	{
		if (ok) return;
		++nFailed;
		char line[256];
		snprintf (line, sizeof(line), "VesselLegacyCallbackTest: FAILED: %s", what);
		oapiWriteLog (line);
	}

	int nSetClassCaps = 0;
	int nLoadState = 0;
	int nSaveState = 0;
	int nPreStep = 0;
	int nPostStep = 0;
	int nVirtualPreStep = 0;
	int nVirtualReplaced = 0;
	int nFailed = 0;
	int loadedValue = 0;
};

} // namespace

DLLCLBK VESSEL *ovcInit (OBJHANDLE hVessel, int fmodel)
{
	return new VesselLegacyCallbackTest (hVessel, fmodel);
}

DLLCLBK void ovcExit (VESSEL *vessel)
{
	delete static_cast<VesselLegacyCallbackTest*>(vessel);
}
