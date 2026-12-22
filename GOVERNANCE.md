# How decisions are made

Owly is started by Sumit ([vilaksh01](https://github.com/vilaksh01)) and built in the open. This page says how a change
gets in and how people take on more of the project, so that nobody has to guess.

## Changes

- Anyone can propose a change in a pull request or an idea in an issue. Small, finished changes with a test land fastest.
- A change that touches many screens, an interface (the protocol, the bridge's commands, saved data) or a decision in
  [docs/adr](docs/adr/README.md) is discussed first, in an issue or a draft pull request, and recorded in a new decision
  page if it is accepted.
- Reviews follow the [engineering handbook](docs/ENGINEERING.md). A reviewer explains the reason for every request, and an
  author who disagrees says why: a good argument changes the answer either way.
- The maintainers decide when people cannot agree, and write down why.

## Maintainers

A maintainer reviews and merges. Anyone who has made several good changes, reviewed other people's with care and been kind
doing it is invited to become one; ask in an issue if you would like to. The people are listed in
[CONTRIBUTORS.md](CONTRIBUTORS.md), and what each did is the record of who is trusted with what.

## Releases

Tagged from a clean checkout by the release workflow, with checksums and a build attestation
([docs/ATTRIBUTION.md](docs/ATTRIBUTION.md)), and a changelog entry for everything a person would notice.

## Conduct and security

Everyone follows the [code of conduct](CODE_OF_CONDUCT.md). Security problems are reported privately, as
[SECURITY.md](SECURITY.md) says.
