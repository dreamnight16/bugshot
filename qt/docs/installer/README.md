# Installer screenshot

`clean-install-3.0.png` was captured from the app installed by
`dist/Bugshot-0.1.0-win64-setup.exe` (23,513,024 bytes, SHA-256
`AF6ED34F149459A36F24BF620E75D7CD54677272A5D35F19B6D3BB1C715F019F`). The
window was launched at 1440x900 logical on a 125% display
(`QT_SCALE_FACTOR=1.25`); the image includes the frame and is 1816x1164, so
the client area is the expected 1800x1125. It shows the fresh-session DNDL
3.0 shell, not a demo session.

The image is 79,577 bytes, SHA-256
`AD248C6DD340222A45D712E1A9B5636583FD527C69806E5EE4A89C26A4AC8915`.

The same run verified the silent install, upgrade-over, and uninstall file
outcomes recorded in `../README.md`. A later run on the same Windows 11 machine
used the default `%LOCALAPPDATA%\Programs\Bugshot` location and verified the
HKCU uninstall entry, the two Start Menu shortcuts, the running-app guard
(install and uninstall exit 2 while `bugshot_qt.exe` runs), uninstall cleanup,
and reinstalling to a 119-file / 85,969,363-byte tree. The remaining bounds are
a system-wide (elevated) install, code signing, and other Windows versions.
