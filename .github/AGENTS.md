# .github

- `workflows/reusable-build.yml` is the only build definition; every other build workflow calls it, and `nightly`, `release` and `debug` then publish its artifact as a GitHub release. Change build steps there.
- Dependabot bumps action versions monthly.
