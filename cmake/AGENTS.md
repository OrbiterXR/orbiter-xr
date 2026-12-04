# cmake

Modules included from the root `CMakeLists.txt`, plus Windows installer (CPack) assets.

- `FindDXSDK.cmake` resolves `DXSDK_DIR` from the cache or the environment.
- `OrbiterVersion.cmake` validates `ORBITER_VERSION` and derives the display name and the MSI version from it; its tests are in `/Tests/Orbiter.Version.cmake`.
- `CPackOptions.cmake.in` is configured with `@ONLY`: its `${...}` references are evaluated at cpack time, once per generator.
- `sanitizer.cmake` is enabled by `-DORBITER_SANITIZER=address` (or `leak`); `tracy.cmake` by `-DORBITER_TRACY_PROFILER=ON`.
- CI does not run CPack; verify installer changes with a local `cpack` run.
