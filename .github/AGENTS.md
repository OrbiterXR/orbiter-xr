# .github

- `workflows/reusable-build.yml` is the only build definition; every other build workflow calls it, and `nightly`, `release` and `debug` then publish its artifact as a GitHub release. Change build steps there.
- `release` and `debug` pass their `version` input to the build as `-DORBITER_VERSION`; every other build is a development build.
- Dependabot bumps action versions monthly.
