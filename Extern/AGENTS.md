# Extern

Third-party dependencies: vendored sources plus projects fetched at configure time with `FetchContent`. Adding one is described in [README.md](README.md).

- Pin `GIT_TAG` to a release tag, never a branch.
- A fetched project must configure under CMake 4 (`cmake_minimum_required` of 3.5 or more, or a `<min>...<max>` range). Bump its tag rather than passing `CMAKE_POLICY_VERSION_MINIMUM`.
- Send shared library output to `${ORBITER_BINARY_ROOT_DIR}` so the build tree runs without installing (see `zlib/CMakeLists.txt`).
