# Security

## Supported versions

Only the [latest release](https://github.com/koth-ia/LucidIsland/releases/latest) gets fixes.

## Reporting a problem

Please do not open a public issue for a security problem. Report it privately:

1. Open the [Security tab](https://github.com/koth-ia/LucidIsland/security) of this repository.
2. Click **Report a vulnerability**.
3. Say what happens, how to reproduce it and which version you have.

Only the maintainer can see the report. You will get an answer there, and credit in the release notes if you want it.

## Checking your download

Download LucidIsland only from [the releases of this repository](https://github.com/koth-ia/LucidIsland/releases). Copies from other sites are not ours.

Starting with version 2.0.0, releases are built by GitHub from the public source code and come with a signed record of where they were built. To check a file, install the [GitHub CLI](https://cli.github.com) and run:

```sh
gh attestation verify LucidIsland.exe --repo koth-ia/LucidIsland
```

You can also compare the file with `SHA256SUMS.txt` from the same release. In PowerShell:

```powershell
Get-FileHash LucidIsland.exe
```

## What the app does on your PC

- It runs as a normal user and never asks for administrator rights.
- It does not connect to the internet and has no updater or telemetry.
- It reads the screen only to draw the glass. Nothing is saved or sent.
- It writes only to `%APPDATA%\LucidIsland` and, if you turn on **Start with Windows**, to one value in the `Run` key of your own user in the registry.
