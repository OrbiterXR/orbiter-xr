# .github

- `workflows/reusable-build.yml` is the only build definition; every other build workflow calls it. Change build steps there.
- `release` builds the release and debug configurations from its `version` input (passed as `-DORBITER_VERSION`) and publishes both zips as one GitHub release; every other build is a development build.
- Releases may be immutable: publish all assets in the step that creates the release, never add them afterwards.
- `pull_request_template.md` and `ISSUE_TEMPLATE/` (issue forms) are the contribution templates; keep the title areas in the PR checklist in sync with the areas in use.
- Dependabot bumps action versions monthly.
