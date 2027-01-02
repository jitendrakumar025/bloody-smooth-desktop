# Security

Please report a weakness privately: on GitHub under **Security > Report a vulnerability**. Do not open an issue for it.
Say which version you have (*Settings > About*) and how to see the problem. Only the newest release gets fixes.

What the program does that matters here:

- It runs without administrator rights. Only *Open as administrator* asks Windows for them, for that one program.
- It connects to GitHub (updates, and contributions if you switch that on), Open-Meteo (weather, if you choose a town) and the
  calendar addresses that you enter. There is no account and no statistics.
- An update is put in place only if its size and SHA-256 are those that GitHub names for the release, and if the new program
  starts. If it does not come up, the old one returns.
- The program from GitHub is not signed. Compare the SHA-256 on the release page with `Get-FileHash bloody-smooth.exe` if you like to be sure.
- What you copied, your to-dos and your settings stay in `%LOCALAPPDATA%\Bloody Smooth` as ordinary files, not encrypted.
