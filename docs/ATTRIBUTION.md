# Credit

Owly belongs to everyone who helps with it. This page is about making sure that everyone gets their credit:
the people who made Owly, and anyone who makes something with it or for it.

## Take credit for what you make

| You made | Put your name |
|---|---|
| A Lua app or script | A comment at the top: `-- by: your name`. Owly shows it under the app in **Settings > Apps** |
| A change to the firmware, the bridge or the docs | Add yourself to [CONTRIBUTORS.md](../CONTRIBUTORS.md) in your pull request |
| A large new file or a big rewrite | `SPDX-FileCopyrightText: 2027 Your Name` under the licence line in that file |
| A port, a fork, a case, a class, a story | The [showcase](SHOWCASE.md) and [stories](STORIES.md) |
| A flavour or a fork of your own | Your own name in its Credits screen, next to the others |

You are welcome to put your name on your own work in your own copy. Nobody has to be removed for you to be
added.

## What the licence asks

Owly is Apache-2.0, which is permissive: use it, change it, sell it, build on it. The licence asks for little in
return: keep the copyright notices in the files you pass on, include the `NOTICE` file, and say what you
changed. That is how the next person finds out where it came from. [Apache's own summary](https://www.apache.org/licenses/LICENSE-2.0)
is short.

The firmware keeps the creator's name in a few places so that it travels with every copy: the `NOTICE`, the file
headers, the Credits screen (Settings > About), the start-up messages and `owly.py --version`. A fork that adds
its own line beside them is exactly how it is meant to be used.

## The name

"Owly" is the name of this project. If you make a version that is very different and share it widely, a
different name keeps people from being confused about which one they have, and a line saying "based on Owly"
is kind. If you are only building on it, you do not need to do anything.

## Which build is this?

Settings > About > Build says **Official release** for a build made by this repository's own release
workflow, and **Community build** for anything you built yourself. Both are fine; it is only a label. Each
release has SHA-256 checksums and a build attestation made by GitHub, so you can check that a file is the
one that was published:

    gh attestation verify owly-core2-full.bin --repo vilaksh01/Owly-Bot
    sha256sum -c images.sha256

## On other boards

The credit lives in the parts that travel to every board: `core/version.h`, the Credits and Build rows in
`apps/settings.cpp`, the web page, the bridge, `NOTICE` and the file headers. A port only changes `hal/` and a
pin table ([PORTING.md](PORTING.md)), so the credit comes along without anyone doing anything. A port built with
another toolchain simply says **Community build** and an unknown commit.

## Keeping the history

The commit history on GitHub is the record of who did what and when. Signing your commits with a key
(`git config commit.gpgsign true`) makes it stronger. A release archived with Zenodo gets a DOI, and
`CITATION.cff` makes GitHub show "Cite this repository". Software Heritage keeps a copy of everything.
