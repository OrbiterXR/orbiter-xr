# .github

- `workflows/reusable-build.yml` is the only build definition; every other build workflow calls it. Change build steps there.
- Every build fetches the SPICE kernels (cache `spice_assets`) and extracts them into the build tree before the `Test` step: `ctest` runs the `scenario` tests, which cannot start without `Kernels/orbiter.bsp`. The packaged builds reuse the same download.
- `workflows/on-push.yml` does not build for changes only in asset folders such as `Scenarios/` or `Textures/`, except `Scenarios/Tests/` and `Scenarios/Delta-glider/Smack!.scn` (the stock scenario of `Scenario.SanityCheck`): the scenario tests run those. When a test runs another stock scenario, re-include it too. Keep the re-includes last in its `paths` list, because the last matching pattern wins.
- `release` builds the release and debug configurations from its `version` input (passed as `-DORBITER_VERSION`) and publishes both zips as one GitHub release; every other build is a development build.
- Releases may be immutable: publish all assets in the step that creates the release, never add them afterwards.
- `pull_request_template.md` and `ISSUE_TEMPLATE/` (issue forms) are the contribution templates; keep the title areas in the PR checklist in sync with the areas in use.
- Dependabot bumps action versions monthly.
