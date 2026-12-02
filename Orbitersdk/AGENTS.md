# Orbitersdk

The add-on SDK shipped to users: public headers (`include/`), samples (`samples/`, `sample_build/`) and SDK docs (`doc/`, `doxygen/`).

- `include/` is the API and ABI that third-party add-ons compile and link against. Add declarations; don't change or remove existing ones.
- The build copies `include/` into `<build>/Orbitersdk/include`; edit the copy here.
- `gcCoreAPI.h` and `gcGUI.h` in the build tree come from `/OVP/D3D9Client`; don't add them here.
