# Script

Lua scripts run by Orbiter, copied verbatim to `<build>/Script`. The Lua bindings are in `/Src/Module/LuaScript/LuaInterpreter`.

- `oapi_init.lua` runs when each interpreter starts; `Interpreter.cpp` matches strings in it, so change both together.
- `Tests/` holds scenario-test scripts; their contract is in `/Tests/README.md`.
