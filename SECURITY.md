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
- Anyone who can plug a cable into Owly can put other firmware on it. Secure boot is not switched on, so the board stays yours.
- A Lua script on the memory card can do anything Owly can do, so only run scripts you have read.
- A paired computer running the bridge can send apps to Owly and run them, and so can any program on
  that computer.
- Messages and notes are stored on the memory card without encryption.

<!-- owly:footer -->
<p align="center"><img src="docs/images/brand/divider.svg" width="100%" alt=""></p>
<p align="center"><a href="README.md">Owly</a> &nbsp;·&nbsp; <a href="docs/README.md">All pages</a> &nbsp;·&nbsp; <a href="docs/USER_GUIDE.md">User guide</a> &nbsp;·&nbsp; <a href="docs/COMMUNITY.md">Community</a> &nbsp;·&nbsp; <a href="CONTRIBUTING.md">Contribute</a></p>
