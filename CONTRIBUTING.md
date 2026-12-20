# Contributing to OrbiterXR

Contributions are welcome as pull requests against `main`.

## You own what you submit

The person who opens a pull request is its author and is fully responsible for it: correctness, licensing, and follow-up on review.

AI-assisted contributions are allowed. Using an AI tool does not change that responsibility. Review, understand, and be ready to explain every line as if you had written it by hand.

## Test before you submit

Test your change thoroughly before opening a pull request.

- Build and run the automated tests as described in [AGENTS.md](./AGENTS.md#build-and-test).
- Exercise the change in the simulator; automated tests cover only part of its behaviour.
- Add or update tests for the behaviour you change. See [Tests/README.md](./Tests/README.md).
- State in the pull request what you tested and how.

## Titles

Prefix commit and pull request titles with the affected area in square brackets, followed by a space and a short imperative summary:

```text
[XRSOUND] Recreate XRSound.log on startup
```

Areas in use are `[CORE]`, `[D3D9]`, `[XRSOUND]`, `[CI]` and `[DOCS]`. Pick the closest one, or name a new area the same way.

## Acceptance

Maintainers reserve the right to decline any contribution, including one that is correct and well tested. For a larger change, open a [discussion](https://github.com/OrbiterXR/orbiter-xr/discussions) first to check that it fits the project.
