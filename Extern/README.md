# How to add new dependency

1. Create a new directory (e.g. `mylib`)
1. Add a line to Extern/CMakeLists.txt: `add_subdirectory(mylib)`
1. Copy `Extern/zlib/CMakeLists.txt` to new directory
1. Edit the file replacing `zlib` with `mylib` and adding new repository URL
1. Add other tweaks to `CMakeLists.txt` as necessary
