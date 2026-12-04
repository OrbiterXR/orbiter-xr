# .github

- `workflows/reusable-build.yml` is the only build definition; every other build workflow calls it. Change build steps there.
- `release` builds the release and debug configurations from its `version` input (passed as `-DORBITER_VERSION`) and publishes both zips as one GitHub release; every other build is a development build.
- Releases may be immutable: publish all assets in the step that creates the release, never add them afterwards.
- Dependabot bumps action versions monthly.
