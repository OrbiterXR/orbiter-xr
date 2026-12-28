// Copyright (c) OrbiterXR contributors
// Licensed under the MIT License

// Slot table behind the vessel callbacks. It depends on nothing else in the core
// so that its rules can be unit-tested without a running simulator.

#ifndef __VESSELCALLBACKTABLE_H
#define __VESSELCALLBACKTABLE_H

#include <array>

template<int N>
class VesselCallbackTable {
public:
	using Fn = void (*)();

	struct Slot {
		Fn fn = nullptr;
		void *context = nullptr;
	};

	// The default is what Unregister restores. It is stored here rather than
	// rebuilt from the caller, which may be a temporary interface instance.
	void SetDefault (int id, Fn fn, void *context)
	{
		if (!Known (id)) return;
		defaults[id] = slots[id] = Slot{fn, context};
	}

	bool Register (int id, Fn fn, void *context)
	{
		if (!Known (id) || !fn) return false;
		slots[id] = Slot{fn, context};
		return true;
	}

	bool Unregister (int id)
	{
		if (!Known (id)) return false;
		slots[id] = defaults[id];
		return true;
	}

	void Clear ()
	{
		slots.fill (Slot{});
		defaults.fill (Slot{});
	}

	bool Has (int id) const { return Known (id) && slots[id].fn; }

	// Unchecked: the core only passes ids of its own callbacks
	const Slot &operator[] (int id) const { return slots[id]; }

	static constexpr bool Known (int id) { return id >= 0 && id < N; }

private:
	std::array<Slot, N> slots{};
	std::array<Slot, N> defaults{};
};

#endif // !__VESSELCALLBACKTABLE_H
