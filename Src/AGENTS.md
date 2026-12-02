# Src

Simulator code. `Orbiter/` builds `Orbiter.exe`; every other folder builds libraries or modules it loads at runtime.

| Folder | Builds | Output in build tree |
| --- | --- | --- |
| `Orbiter/` | core executable | root |
| `Orbitersdk/` | `Orbitersdk.lib`, linked into every module | `Orbitersdk/lib` |
| `DlgCtrl/` | `DlgCtrl.lib`, dialog controls | `Orbitersdk/lib` |
| `Module/LuaScript/` | Lua interpreter and bindings | root |
| `Celbody/` | celestial body modules | `Modules/Celbody` |
| `Vessel/` | vessel modules | `Modules` |
| `Plugin/` | MFDs and plugins | `Modules/Plugin` |

- The add-on API headers are in `/Orbitersdk/include`, not here; read that folder's `AGENTS.md` before changing them.
- Unit tests for core code go in `/Tests`.
