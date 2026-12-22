<h1 align="center"><img src="docs/images/brand/pages/governance.svg" alt="How decisions are made" width="100%"></h1>

Owly is started by Sumit ([vilaksh01](https://github.com/vilaksh01)) and built in the open. This page says how a change
gets in and how people take on more of the project, so that nobody has to guess.

## Changes

- Anyone can propose a change in a pull request or an idea in an issue. Small, finished changes with a test land fastest.
- A change that touches many screens, an interface (the protocol, the bridge's commands, saved data) or a decision in
  [docs/DECISIONS.md](docs/DECISIONS.md) is discussed first, in an issue or a draft pull request, and recorded there
  if it is accepted.
- Reviews follow the [engineering handbook](docs/ENGINEERING.md). A reviewer explains the reason for every request, and an
  author who disagrees says why: a good argument changes the answer either way.
- The maintainers decide when people cannot agree, and write down why.

## Maintainers

A maintainer reviews and merges. Anyone who has made several good changes, reviewed other people's with care and been kind
doing it is invited to become one; ask in an issue if you would like to. The people are listed in
[CONTRIBUTORS.md](CONTRIBUTORS.md), and what each did is the record of who is trusted with what.

## Branches

- `main` is always releasable. Nobody pushes to it directly; changes arrive as pull requests that are
  reviewed, up to date with `main`, and pass the `check`, `bridge` and `bridge-oldest-python` jobs in CI.
- Work happens on short branches named for the change (`fix/`, `feature/`, `docs/`), taken from `main` and
  deleted after the merge. Pull requests are squash-merged unless each of their commits is worth keeping.
- A fix to an older release goes in a `release/X.Y` branch, started from that release's tag, and is
  also made on `main`.
- The settings that hold this in place are on the repository's Settings page: branch protection on
  `main` (pull request, passing checks, no force-pushes), squash merging, and deleting branches after
  they are merged.

## Releases

Tagged `vX.Y.Z` on `main`, built from a clean checkout by the release workflow, with checksums and a build attestation
([docs/RELEASE.md](docs/RELEASE.md#check-a-download)), and a changelog entry for everything a person would notice.

## Conduct and security

Everyone follows the [code of conduct](CODE_OF_CONDUCT.md). Security problems are reported privately, as
[SECURITY.md](SECURITY.md) says.

<!-- owly:footer -->
<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="README.md">Owly</a> &nbsp;·&nbsp; <a href="docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="CONTRIBUTING.md">Contribute</a></p>
