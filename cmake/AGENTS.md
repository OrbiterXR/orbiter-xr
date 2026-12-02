# cmake

Modules included from the root `CMakeLists.txt`, plus Windows installer (CPack) assets.

- `FindDXSDK.cmake` resolves `DXSDK_DIR` from the cache or the environment.
- `sanitizer.cmake` is enabled by `-DORBITER_SANITIZER=address` (or `leak`); `tracy.cmake` by `-DORBITER_TRACY_PROFILER=ON`.
- CI does not run CPack; verify installer changes with a local `cpack` run.
