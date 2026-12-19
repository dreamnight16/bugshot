# Installer

`clean-install-1.2.0.png` was captured from the application installed by
`dist/Bugshot-1.2.0-win64-setup.exe` (23,512,913 bytes, SHA-256
`883ADE45DBE80A6215D2C7492A2C3155446042E63246E201F58FA7E5BC343111`). The
window was launched at 1440x900 logical on a 125% display, so the client area
is 1800x1125. The 1.2.1 installer ships the same `bugshot_qt.exe`, so the
screenshot matches the published 1.2.1 installer. It does not show the
DNDL 4.0 build in the current tree.

The image is 67,401 bytes, SHA-256
`2C817F41FBE1D9973CE798702B9E638361BF0A98DA1480AB0FAA4B8662653847`.

`dist/Bugshot-1.2.1-win64-setup.exe` is 23,619,055 bytes, SHA-256
`2765A68226B04344BA6C93B8EAF3A97E1DE6C071EAE555FCA6ADF24EBC1D6E2C`.

The 1.2.1 installer run on Windows 11 verified:

- upgrade from 1.2.0 with an extra file in the install directory: exit 0, 119 files, the extra file is removed
- clean silent install to a custom `/D` directory: exit 0, 119 files / 86,072,501 bytes
- default `%LOCALAPPDATA%\Programs\Bugshot` install: exit 0, HKCU `BugshotQt` entry with `DisplayVersion 1.2.1`, two Start Menu shortcuts
- fresh silent install into a non-empty directory without `bugshot_qt.exe`: exit 0, the unrelated file is kept
- running-app guard: silent install exit 2 while `bugshot_qt.exe` runs, app stays alive
- silent uninstall: exit 0, install directory, HKCU key, and Start Menu folder removed
- `uninstall.exe /S _?=$INSTDIR`: exit 0, leaves `uninstall.exe` behind, as documented

Upgrading replaces the install directory. Files placed there are removed; session
data under `%APPDATA%\DreamNight\Bugshot` is kept.

System-wide (elevated) install, code signing, and other Windows versions remain
unverified.
