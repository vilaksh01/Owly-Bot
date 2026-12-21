# Security

If you find a security problem, please report it privately using **Security > Report a
vulnerability** on the project's GitHub page. Please do not open a public issue. Tell us what you
did, what happened, and which version you used (see **Settings > About**).

This is what Owly protects today, and where it falls short:

- Bluetooth connections are encrypted and need the six digit code shown on the device.
- The web page needs the PIN shown on the device, but it is not encrypted. Only use it on a network
  you trust.
- Firmware updates are **not signed** yet. They need the PIN and a tap on the device.
- A Lua script on the memory card can do anything Owly can do, so only run scripts you have read.
- A paired computer running the bridge can send apps to Owly and run them, and so can any program on
  that computer.
- Messages and notes are stored on the memory card without encryption.
