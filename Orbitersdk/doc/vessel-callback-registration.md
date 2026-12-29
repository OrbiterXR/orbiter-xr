# Vessel callback registration

`VESSELEXT` is the vessel interface class for new add-ons. A vessel registers its callbacks at run time instead of overriding `clbk*` virtual methods, so the interface can grow without a `VESSEL5`, and an add-on and a core built from different SDK versions still load and run together.

## Use

```cpp
class MyVessel: public VESSELEXT {
public:
	MyVessel (OBJHANDLE hVessel, int fmodel): VESSELEXT (hVessel, fmodel)
	{
		Register<clbk::SetClassCaps, &MyVessel::SetClassCaps> ();
		Register<clbk::PreStep, &MyVessel::PreStep> ();
	}
	void SetClassCaps (FILEHANDLE cfg);
	void PreStep (double simt, double simdt, double mjd);
};
```

- `Register` may be called at any time: in the constructor, from another callback, or later in the session. Registering an id again replaces the previous binding.
- `Register` returns `false` when the running core does not know the callback id. The vessel decides whether it can do without that callback.
- `Unregister<clbk::X> ()` restores the default behaviour.
- Only the interface returned by `ovcInit` can change bindings: on any other `VESSELEXT` instance for the vessel, `Register` and `Unregister` return `false` once `ovcInit` has returned.
- A free function or captureless lambda can be registered with a context pointer: `Register<clbk::X> (fn, context)`.
- With multiple inheritance, a method implemented in a separate base class outside the `VESSELEXT` inheritance chain cannot be registered directly; it does not compile. Register a method of the vessel class that calls it, or a lambda with a pointer to that base as context.
- A tag is named after its method without the `clbk` prefix. Where the method is overloaded, `PanelMouseEventEx` and `PanelRedrawEventEx` are the `VESSEL3` versions with a context argument, `DrawHUD` is the `Sketchpad` version and `DrawHUDGDI` the superseded device context version, which the core never calls.
- A callback that wants the default behaviour as well calls the base implementation explicitly, e.g. `VESSEL2::clbkSaveState (scn)`.
- The module entry points `ovcInit` and `ovcExit` are unchanged.

## Use from VESSEL2, VESSEL3 and VESSEL4

An add-on whose DLL must also load on an Orbiter without this feature (mainline Orbiter) cannot derive from `VESSELEXT`, because it would import symbols that are missing there. It keeps its `VESSEL2`–`VESSEL4` base and its virtual methods, and registers callbacks where the running core supports that:

```cpp
#include "Orbitersdk.h"
#include "VesselCallbackAPI.h"

void MyVessel::clbkSetClassCaps (FILEHANDLE cfg) // MyVessel: public VESSEL4
{
	if (!vesselcallback::Register<clbk::PreStep, &MyVessel::PreStep> (this)) {
		// no support: the core keeps calling MyVessel::clbkPreStep
	}
}
```

- `Register` may be called from `clbkSetClassCaps` on. In the constructor and in `ovcInit` it returns `false`, because the core binds the virtual methods only when `ovcInit` returns.
- A registered callback replaces the virtual method for calls made by the core. `vesselcallback::Unregister<clbk::X> (this)` restores the virtual method.
- `vesselcallback::Supported<clbk::X> ()` may be called at any time, also in the constructor.
- All three return `false` on a core without the feature and for an id the core does not know. As for `VESSELEXT`, only the interface returned by `ovcInit` can change bindings.
- A module that calls the virtual method itself still gets the virtual method, not the registered callback: only `VESSELEXT` has the forwarders. This includes `clbkGeneric`, which the core never calls and the Lua interpreter calls directly, so keep overriding it.
- `Register<clbk::X> (this, fn, context)` takes a free function. The multiple inheritance limit of `VESSELEXT` does not apply, because the vessel class is known from `this`.

## Model

```mermaid
flowchart LR
	core[Core call site] -->|"slot[id].fn(ctx, args)"| slot[Slot table in core Vessel]
	slot --> reg[Registered add-on function]
	slot --> def[Default: VESSELn::clbkX base]
	slot --> ad[Legacy adapter: virtual clbkX]
	plugin[Plugin calling a virtual] --> fin[VESSELEXT final override] --> slot
```

- Every core-side vessel object owns one slot table: a fixed array indexed by callback id. A slot is a function pointer and a context pointer.
- The core calls every vessel callback through this table. This is the only dispatch path; the core never casts to `VESSEL2`, `VESSEL3` or `VESSEL4` to call a virtual directly.
- A registered callback costs one indirect call: the typed `Register` template generates a static thunk with the member function inlined into it.

| Vessel interface | Slot contents |
| --- | --- |
| `VESSEL` | empty: the core runs its no-module behaviour |
| `VESSEL2`, `VESSEL3`, `VESSEL4` | adapters that call the virtual method, installed by the core when `ovcInit` returns; replaced per id by `vesselcallback::Register` |
| `VESSELEXT` | the base-class default for every slot, replaced per id by `Register` |

Adapters are bound to the interface that `ovcInit` returns, not in the `VESSEL2`–`VESSEL4` constructors: a module may create further interface instances for a vessel, and those must not receive its callbacks. For the same reason a `VESSELEXT` constructed for a vessel that already has its module interface leaves the table unchanged.

`VESSELEXT` derives from `VESSEL4` and reports `Version() == 4`. It overrides every `clbk*` virtual as `final` and forwards it to the slot table, so:

- a plugin that casts a vessel to `VESSEL3` and calls `clbkGeneric` reaches the registered callback;
- a vessel class cannot override a virtual and register a callback for the same event.

## Compatibility rules

| Rule | Consequence |
| --- | --- |
| Callback ids are append-only; an id is never reused or renumbered. | An add-on built against an old SDK keeps working on any newer core. |
| An id fixes its C signature `R (*)(void *context, Args...)` for good. A changed signature is a new id. | No binary breaks from changed parameters. |
| `RegisterCallback` rejects an id the core does not know and returns `false`. | An add-on built against a new SDK loads on an older core and can degrade. |
| An unregistered slot runs the default. | A newer core's new callbacks need nothing from old add-ons. |
| `VESSELEXT` adds no data members and no new virtual methods. All state is in the core. | The class layout and vtable are frozen; new callbacks are new ids only. |

The exported entry points are untyped and never change:

```cpp
bool VESSELEXT::RegisterCallback (int id, VesselCallbackFn fn, void *context);
bool VESSELEXT::UnregisterCallback (int id);
static bool VESSELEXT::CallbackSupported (int id);
```

For `VESSEL2`–`VESSEL4` modules the core exports the same operations with C linkage:

```cpp
bool oapiRegisterVesselCallback (VESSEL *vessel, int id, VesselCallbackFn fn, void *context);
bool oapiUnregisterVesselCallback (VESSEL *vessel, int id);
bool oapiVesselCallbackSupported (int id);
```

The SDK headers do not declare them, so an add-on cannot import them by accident. `VesselCallbackAPI.h` looks them up with `GetProcAddress` in the executable of the process. This keeps working if the core moves to a DLL and `Orbiter.exe` forwards its exports ([#66](https://github.com/OrbiterXR/orbiter-xr/issues/66)), because `GetProcAddress` follows forwarders.

The typed layer (`clbk::` tags and the `Register` templates) is header-only. Each tag declares its id and signature, so a mismatched function fails to compile.

## Adding a callback

1. Append a `clbk::` tag with the next free id and its signature to the SDK header.
2. Give the slot a default in the core and raise `Vessel::nCallback` to cover the new id.
3. Dispatch it from the core call site.

No existing declaration changes.

## Why

- **Slot table in the core, not in the add-on class.** The add-on never sees the table's size or layout, so the core can extend it freely.
- **Integer ids with typed tags, not names.** Signatures are checked at compile time and registration needs no string lookup. A name would bind as late, but an add-on could register a function of the wrong type.
- **One dispatch path with adapters for `VESSEL2`–`VESSEL4`.** Each call site holds one rule instead of a version check per interface generation. Existing vessels pay one extra indirect call per callback.
- **Defaults instead of empty slots on `VESSELEXT`.** Call sites need no "is it registered" branch, and unregistering cannot leave a vessel without behaviour.

- **Run-time lookup for `VESSEL2`–`VESSEL4`, not an import library.** One missing import keeps Windows from loading the whole DLL, so an add-on could not even ask whether the feature exists.
- **A separate header for that lookup.** `VesselAPI.h` does not include `<windows.h>`, and add-ons that do not need the lookup should not get it.

## Why not derive from VESSEL

`VESSEL` has no vtable, which would make `VESSELEXT` free of the frozen virtual layout. But plugins identify capable vessels by `Version() >= n` and cast to `VESSEL2` or `VESSEL3`; a `VESSELEXT` below `VESSEL4` would either look like a bare `VESSEL` to them or crash them.

## Why not add VESSEL5

Every new virtual method changes the vtable that add-ons compile against. An add-on built for `VESSEL5` cannot load on a core that only has `VESSEL4`, and each generation adds another version check to every core call site.
