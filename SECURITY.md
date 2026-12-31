<h1 align="center"><img src="docs/images/brand/pages/security.svg" alt="Security" width="100%"></h1>

If you find a security problem, please report it privately using **Security > Report a
vulnerability** on the project's GitHub page. Please do not open a public issue. Tell us what you
did, what happened, and which version you used (see **Settings > About**).

This is what Owly protects today, and where it falls short:

- Bluetooth connections are encrypted and need the six digit code shown on the device.
- The web page needs the PIN shown on the device, but it is not encrypted. Only use it on a network
  you trust.
- An Owly running an official release only takes updates signed with the project's key, over Wi-Fi or from the card, and
  still asks for the PIN and a tap. A signed older version is accepted too. If you built your own version, your Owly takes any Owly build.
- The bridge on a computer replaces itself only with one that is signed with the same key and newer than itself. It asks GitHub once
  a day, and sends nothing about you. `owly.py update --off` stops that.
- Anyone who can plug a cable into Owly can put other firmware on it. Secure boot is not switched on, so the board stays yours.
- A Lua script on the memory card can do anything Owly can do, so only run scripts you have read.
- A paired computer running the bridge can send apps to Owly and run them, and so can any program on
  that computer.
- Messages and notes are stored on the memory card without encryption.

## What happens to a report

1. The maintainer reads it and answers on the private page GitHub makes for it. Owly is a project of volunteers, so there is no
   promised time. If you hear nothing for two weeks, write there again.
2. We try to make it happen ourselves, and tell you whether we can. What a stranger can do from a distance comes first, then what
   needs a paired computer or phone, then what needs Owly in the hand.
3. The fix is prepared in private, with a test that fails without it.
4. The fix is released, for the newest version only. The [changelog](CHANGELOG.md) and a security advisory on GitHub say what was
   wrong, who is affected and what to do.
5. You are credited in the advisory, unless you would rather not be. Please keep the details to yourself until then.

Owly itself does not look for updates; only the bridge does. To hear about them, choose **Watch > Custom > Releases** and **Security alerts** on the
project's GitHub page. What we do if the key that signs updates leaks is in [RELEASE.md](docs/RELEASE.md#signed-updates).

A weakness in the list above is known, and an idea for closing one is welcome as a normal issue. A way around one of the protections
is what to report in private, and so is anything that lets one device, app or message do more than this page says.

<!-- owly:footer -->
<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="README.md">Owly</a> &nbsp;·&nbsp; <a href="docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="CONTRIBUTING.md">Contribute</a></p>
