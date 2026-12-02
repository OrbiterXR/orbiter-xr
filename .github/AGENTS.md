# .github

- `workflows/reusable-build.yml` is the only build definition; every other build workflow calls it, and `nightly`, `release` and `debug` then publish its artifact as a GitHub release. Change build steps there.
- `changelog.yml` prepends each merged PR's title and body to `CHANGELOG.md`; `archive-changelog.yml` moves it to `Doc/ChangeLog/` on release. Write PR descriptions as release notes.
- Dependabot bumps action versions monthly.
