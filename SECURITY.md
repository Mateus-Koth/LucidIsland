# Security

## Supported versions

Only the [latest release](https://github.com/Mateus-Koth/LucidIsland/releases/latest) gets fixes.

## Reporting a problem

Please do not open a public issue for a security problem. Report it privately:

1. Open the [Security tab](https://github.com/Mateus-Koth/LucidIsland/security) of this repository.
2. Click **Report a vulnerability**.
3. Say what happens, how to reproduce it and which version you have.

Only the maintainer can see the report. You will get an answer there, and credit in the release notes if you want it.

## Checking your download

Download LucidIsland only from [the releases of this repository](https://github.com/Mateus-Koth/LucidIsland/releases). Copies from other sites are not ours.

Starting with version 2.0.0, releases are built by GitHub from the public source code and come with a signed record of where they were built. To check a file, install the [GitHub CLI](https://cli.github.com) and run:

```sh
gh attestation verify LucidIsland.exe --repo Mateus-Koth/LucidIsland
```

You can also compare the file with `SHA256SUMS.txt` from the same release. In PowerShell:

```powershell
Get-FileHash LucidIsland.exe
```

## What the app does on your PC

- It runs as a normal user and never asks for administrator rights.
- It connects only to GitHub, always over HTTPS: once a day to ask for the number of the latest version, and to download that version when you click to update. It sends nothing about you or your PC, although GitHub can see your IP address, as any website can. You can turn the daily check off in the **System** tab. There is no telemetry.
- It never installs anything without your click.
- It reads the screen only to draw the glass. Nothing is saved or sent.
- It asks Windows what is playing to show the music island, and looks at the titles of the open browser windows to leave YouTube videos out. Nothing is saved or sent. You can turn music off in the **Items** tab, and then none of this runs.
- It reads your wallpaper file to draw the glass when it cannot read the screen, and to show the styles on it. If you use Wallpaper Engine, it also reads the settings file of that program while the LucidIsland settings are open, to find out which wallpaper is on.
- To show the tray icons that programs do not send again, it reads the list of tray icons that Windows keeps for your user.
- It writes only to `%APPDATA%\LucidIsland`, to one shortcut in your Start menu and, if you turn on **Start with Windows**, to one value in the `Run` key of your own user in the registry. If you delete the shortcut, it does not come back. During an update it also replaces its own `.exe`, using two temporary files next to it.

## How updates are checked

When you click to update, LucidIsland downloads `LucidIsland.exe` from the releases of this repository. It only accepts the file if it matches `SHA256SUMS.txt` from the same release and really is the version that was announced, newer than yours. Otherwise the file is thrown away and nothing changes. If the new version does not open, the previous one is put back.

This protects you from damaged or incomplete downloads. To also confirm that a file was built by GitHub from the public source code, use the `gh attestation verify` command above.
