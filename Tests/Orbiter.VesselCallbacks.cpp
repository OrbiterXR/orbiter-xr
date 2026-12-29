// Unit tests and dispatch benchmark for the vessel callback slot table
// (Src/Orbiter/VesselCallbackTable.h) and the typed layer of VesselAPI.h.
//
// The benchmark is hidden from the normal run; start it from the build root with
//   Orbiter.VesselCallbacks.exe "[benchmark]"

#define NOMINMAX
#include "DrawAPI.h"
#include "OrbiterAPI.h"
#include "VesselAPI.h"
#include "VesselCallbackAPI.h"
#include "VesselCallbackTable.h"

#include "catch2/catch_all.hpp"

namespace {

using Table = VesselCallbackTable<4>;

void Default () {}
void First () {}
void Second () {}

struct Target {
	double sum = 0.0;
	int calls = 0;

	void PreStep (double simt, double simdt, double mjd)
	{
		sum += simt + 2.0*simdt + 4.0*mjd;
		++calls;
	}

	int ConsumeBufferedKey (DWORD key, bool down, char *kstate)
	{
		kstate[0] = down ? 1 : 0;
		return (int)key + 1;
	}

	bool VCMouseEvent (int id, int event, VECTOR3 &p)
	{
		p.x = id + event;
		return true;
	}

	void GetRadiationForce (const VECTOR3 &mflux, VECTOR3 &F, VECTOR3 &pos) const noexcept
	{
		F = mflux;
		pos.z = 1.0;
	}

	// For the benchmark: as little work as possible, so that the call dominates
	void CountStep (double, double, double) { ++calls; }

	void WrongParameter (double, double, float) {}
	int WrongReturn (double, double, double) { return 0; }
};

template<class Tag, auto Method>
vesselcallback::Fn<Tag> Thunk ()
{
	return &vesselcallback::Abi<typename Tag::Signature>::template MemberThunk<Target, Method>;
}

static_assert (vesselcallback::Matches<clbk::PreStep, &Target::PreStep>);
static_assert (vesselcallback::Matches<clbk::GetRadiationForce, &Target::GetRadiationForce>);
static_assert (!vesselcallback::Matches<clbk::PreStep, &Target::WrongParameter>);
static_assert (!vesselcallback::Matches<clbk::PreStep, &Target::WrongReturn>);
static_assert (!vesselcallback::Matches<clbk::PostCreation, &Target::PreStep>);

template<class... Tags>
constexpr bool IdsAreSequential ()
{
	int expected = 0;
	return ((Tags::Id == expected++) && ...);
}

// The ids are part of the binary interface: a new one goes to the end of this list
static_assert (IdsAreSequential<
	clbk::SetClassCaps, clbk::SaveState, clbk::LoadStateEx, clbk::SetStateEx,
	clbk::PostCreation, clbk::FocusChanged, clbk::PreStep, clbk::PostStep,
	clbk::PlaybackEvent, clbk::VisualCreated, clbk::VisualDestroyed, clbk::DrawHUDGDI,
	clbk::RCSMode, clbk::ADCtrlMode, clbk::HUDMode, clbk::MFDMode,
	clbk::NavMode, clbk::DockEvent, clbk::Animate, clbk::ConsumeDirectKey,
	clbk::ConsumeBufferedKey, clbk::LoadGenericCockpit, clbk::LoadPanel, clbk::PanelMouseEvent,
	clbk::PanelRedrawEvent, clbk::LoadVC, clbk::VCMouseEvent, clbk::VCRedrawEvent,
	clbk::PanelMouseEventEx, clbk::PanelRedrawEventEx, clbk::Generic, clbk::LoadPanel2D,
	clbk::DrawHUD, clbk::RenderHUD, clbk::GetRadiationForce, clbk::NavProcess> ());

} // namespace

TEST_CASE ("An empty slot reports empty", "[vesselcallbacks]")
{
	Table table;
	for (int id = 0; id < 4; id++) {
		CHECK_FALSE (table.Has (id));
		CHECK (table[id].fn == nullptr);
		CHECK (table[id].context == nullptr);
	}
}

TEST_CASE ("Registering replaces a binding and unregistering restores the default", "[vesselcallbacks]")
{
	Table table;
	int base = 0, a = 0, b = 0;
	table.SetDefault (1, &Default, &base);
	REQUIRE (table.Has (1));
	CHECK (table[1].fn == &Default);

	REQUIRE (table.Register (1, &First, &a));
	CHECK (table[1].fn == &First);
	CHECK (table[1].context == &a);

	REQUIRE (table.Register (1, &Second, &b));
	CHECK (table[1].fn == &Second);
	CHECK (table[1].context == &b);

	REQUIRE (table.Unregister (1));
	CHECK (table[1].fn == &Default);
	CHECK (table[1].context == &base);

	CHECK_FALSE (table.Has (0));
}

TEST_CASE ("Unregistering a slot without a default empties it", "[vesselcallbacks]")
{
	Table table;
	REQUIRE (table.Register (2, &First, nullptr));
	REQUIRE (table.Unregister (2));
	CHECK_FALSE (table.Has (2));
}

TEST_CASE ("Unknown ids are rejected", "[vesselcallbacks]")
{
	Table table;
	for (int id : {-1, 4, 1000}) {
		CHECK_FALSE (table.Register (id, &First, nullptr));
		CHECK_FALSE (table.Unregister (id));
		CHECK_FALSE (table.Has (id));
		CHECK_FALSE (Table::Known (id));
	}
}

TEST_CASE ("A null function is rejected and keeps the binding", "[vesselcallbacks]")
{
	Table table;
	table.SetDefault (0, &Default, nullptr);
	CHECK_FALSE (table.Register (0, nullptr, nullptr));
	CHECK (table[0].fn == &Default);
}

TEST_CASE ("Clear empties slots and defaults", "[vesselcallbacks]")
{
	Table table;
	table.SetDefault (0, &Default, nullptr);
	table.Clear ();
	CHECK_FALSE (table.Has (0));
	REQUIRE (table.Unregister (0));
	CHECK_FALSE (table.Has (0));
}

TEST_CASE ("A typed thunk passes arguments and return values through", "[vesselcallbacks]")
{
	Target target;

	Thunk<clbk::PreStep, &Target::PreStep> () (&target, 1.0, 10.0, 100.0);
	CHECK (target.sum == 421.0);
	CHECK (target.calls == 1);

	char kstate = 0;
	CHECK (Thunk<clbk::ConsumeBufferedKey, &Target::ConsumeBufferedKey> () (&target, 41, true, &kstate) == 42);
	CHECK (kstate == 1);

	VECTOR3 p = {0, 0, 0};
	CHECK (Thunk<clbk::VCMouseEvent, &Target::VCMouseEvent> () (&target, 3, 4, p));
	CHECK (p.x == 7.0);

	const VECTOR3 mflux = {1, 2, 3};
	VECTOR3 F = {0, 0, 0}, pos = {0, 0, 0};
	Thunk<clbk::GetRadiationForce, &Target::GetRadiationForce> () (&target, mflux, F, pos);
	CHECK (F.y == 2.0);
	CHECK (pos.z == 1.0);
}

namespace {

// Never constructed: this test does not link the simulator
struct LegacyVessel: public VESSEL4 {
	void PreStep (double, double, double) {}
};

} // namespace

// This executable exports no Orbiter functions, like an Orbiter without callback
// registration. Scenario.VesselLegacyCallbacks covers an Orbiter which has it.
TEST_CASE ("The helper for older interfaces fails cleanly without core support", "[vesselcallbacks]")
{
	LegacyVessel *vessel = nullptr;
	CHECK_FALSE (vesselcallback::Supported<clbk::PreStep> ());
	CHECK_FALSE (vesselcallback::Register<clbk::PreStep, &LegacyVessel::PreStep> (vessel));
	CHECK_FALSE (vesselcallback::Register<clbk::PreStep> (vessel, [](void *, double, double, double) {}, nullptr));
	CHECK_FALSE (vesselcallback::Unregister<clbk::PreStep> (vessel));
}

// ---------------------------------------------------------------------------
// Benchmark

namespace {

// Stand-in for the VESSEL / VESSEL2 pair, so that the baseline is the dispatch
// the core used before the slot table without linking the simulator
struct FakeVessel {
	short version = 1;
	int Version () const { return version; }
};

struct FakeVessel2: public FakeVessel {
	int calls = 0;
	virtual void clbkPreStep (double, double, double) { ++calls; }
};

// Read through a volatile pointer so the compiler cannot devirtualise the calls
FakeVessel2 g_fake;
FakeVessel *volatile g_vessel = &g_fake;

constexpr int CallsPerRun = 1000;

int DispatchSlot (const VesselCallbackTable<1> &table)
{
	for (int i = 0; i < CallsPerRun; i++) {
		if (table.Has (0)) {
			const auto &slot = table[0];
			reinterpret_cast<vesselcallback::Fn<clbk::PreStep>>(slot.fn) (slot.context, i, 0.5, 1.0);
		}
	}
	return g_fake.calls;
}

} // namespace

TEST_CASE ("Vessel callback dispatch cost", "[.][benchmark]")
{
	Target target;
	VesselCallbackTable<1> registered, adapter;
	volatile bool bind = true;
	if (bind) {
		registered.Register (0, reinterpret_cast<VesselCallbackFn>(Thunk<clbk::PreStep, &Target::CountStep> ()), &target);
		adapter.Register (0, reinterpret_cast<VesselCallbackFn>(
			&vesselcallback::Abi<clbk::PreStep::Signature>::MemberThunk<FakeVessel2, &FakeVessel2::clbkPreStep>),
			static_cast<FakeVessel2*>(g_vessel));
	}

	// Hide the slot contents from the optimiser, as they are hidden in the core
	const VesselCallbackTable<1> *volatile pRegistered = &registered;
	const VesselCallbackTable<1> *volatile pAdapter = &adapter;

	BENCHMARK ("1000 x version check + virtual call") {
		for (int i = 0; i < CallsPerRun; i++) {
			FakeVessel *v = g_vessel;
			if (v->Version () >= 1)
				static_cast<FakeVessel2*>(v)->clbkPreStep (i, 0.5, 1.0);
		}
		return g_fake.calls;
	};

	BENCHMARK ("1000 x slot -> registered thunk") {
		DispatchSlot (*pRegistered);
		return target.calls;
	};

	BENCHMARK ("1000 x slot -> legacy adapter -> virtual") {
		return DispatchSlot (*pAdapter);
	};
}
