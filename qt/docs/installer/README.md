# Installer screenshot

`clean-install-1.2.0.png` was captured from the app installed by
`dist/Bugshot-1.2.0-win64-setup.exe` (23,512,913 bytes, SHA-256
`883ADE45DBE80A6215D2C7492A2C3155446042E63246E201F58FA7E5BC343111`). The
window was launched at 1440x900 logical on a 125% display, so the client area
is 1800x1125. It shows the fresh-session DNDL 3.0 shell.

The image is 67,401 bytes, SHA-256
`2C817F41FBE1D9973CE798702B9E638361BF0A98DA1480AB0FAA4B8662653847`.

The same installer run on Windows 11 verified:

- clean silent install to a custom `/D` directory: exit 0, 119 files / 85,969,362 bytes
- default `%LOCALAPPDATA%\Programs\Bugshot` install: exit 0, 119 files / 85,969,362 bytes, HKCU `BugshotQt` entry with `DisplayVersion 1.2.0`, two Start Menu shortcuts
- running-app guard: silent install exit 2 while `bugshot_qt.exe` runs, app stays alive
- silent uninstall: exit 0, install directory, HKCU key, and Start Menu folder removed
- reinstall: exit 0, 119 files / 85,969,362 bytes

System-wide (elevated) install, code signing, other Windows versions, and stale-file cleanup on upgrade remain unverified.
