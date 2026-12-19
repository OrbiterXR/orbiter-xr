# .github

- `workflows/reusable-build.yml` is the only build definition; every other build workflow calls it. Change build steps there.
- Every build fetches the SPICE kernels (cache `spice_assets`) and extracts them into the build tree before the `Test` step: `ctest` runs the `scenario` tests, which cannot start without `Kernels/orbiter.bsp`. The packaged builds reuse the same download.
- `release` builds the release and debug configurations from its `version` input (passed as `-DORBITER_VERSION`) and publishes both zips as one GitHub release; every other build is a development build.
- Releases may be immutable: publish all assets in the step that creates the release, never add them afterwards.
- Dependabot bumps action versions monthly.
