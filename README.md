<div align="center">

<img src="docs/icon.png" width="96" alt="LucidIsland icon">

# LucidIsland

**The Windows 11 taskbar as two islands of glass.**

![Windows 11](https://img.shields.io/badge/Windows-11-2f7df6?style=flat-square)
![C++17](https://img.shields.io/badge/C%2B%2B-17-6a5cf5?style=flat-square)
![Single 0.9 MB file](https://img.shields.io/badge/single_file-0.9_MB-a35bf0?style=flat-square)
![No installer](https://img.shields.io/badge/installer-none-e0569b?style=flat-square)

[**Download**](../../releases/latest) · [What's new](#whats-new) · [Features](#features) · [Mouse shortcuts](#mouse-shortcuts) · [FAQ](#faq) · [Security](SECURITY.md) · [Build](#build)

<img src="docs/demo.gif" width="100%" alt="The mouse moves over the icons on the island and they grow. Thumbnails of the open windows appear. Then the volume panel opens and the sound output is switched.">

</div>

LucidIsland puts two floating islands where your taskbar used to be. The one in the middle holds your apps. The one on the right holds the tray, network, volume, battery, time and date. The glass really bends and blurs whatever is behind it, and changes along with it.

Your original taskbar is never modified, only hidden. Close LucidIsland and it comes back.

## Download

1. Get the `.exe` from the [latest release](../../releases/latest).
2. Open it. There is no installer and it does not ask for administrator rights.
3. Right-click the island on the right and choose **Customize…**

To open it together with Windows, turn on **Start with Windows** in the **System** tab of that window.

> [!NOTE]
> The app is not digitally signed, so Windows may say it does not recognize it. You can [check that your download is genuine](SECURITY.md#checking-your-download) or [build it yourself](#build).

## What's new

**Version 2.3** tells you when there is a new version, and [updates itself when you click](#one-click-updates). The app is also 40% smaller. The full list is in the [release notes](../../releases/latest).

<img src="docs/update.gif" width="100%" alt="A small notice says that version 2.4.0 is available. One click, it downloads, the islands reopen and the notice says Updated to version 2.4.0.">

**Version 2.2** brought the [glass calendar](#glass-calendar) and [islands on every monitor](#islands-on-every-monitor).

## Features

### Glass calendar

Click the time and the calendar opens, in place of the Windows panel. Scroll to change the month and the pages slide by.

<table>
<tr>
<td width="33%"><img src="docs/calendar.gif" alt="The calendar changes from December to March and back, with the pages sliding sideways"></td>
<td width="33%"><img src="docs/calendar-day.png" alt="December 25 is selected and the calendar says it is in 9 days"></td>
<td width="33%"><img src="docs/calendar-year.png" alt="The twelve months of 2026, with December in blue"></td>
</tr>
<tr>
<td valign="top"><b>Month by month.</b> Use the arrows, the mouse wheel or the arrow keys.</td>
<td valign="top"><b>How far away is it?</b> Click a day to find out. <b>Today</b> brings you back.</td>
<td valign="top"><b>The whole year.</b> Click the month name to jump to any other month.</td>
</tr>
</table>

Your Windows notifications are still one click away, at the bottom of the calendar. In the **Items** tab you can choose the first day of the week, or go back to the Windows panel.

### Islands on every monitor

<img src="docs/two-monitors.png" width="100%" alt="Two monitors side by side, each with its own pair of islands">

Plug in another monitor and it gets its own islands, sized for that screen. In the **Monitors** tab you can choose everything, only the apps or only the clock, and whether each screen lists every app or just the ones open on it. If a game takes over one monitor, the islands on the other keep working.

### Live window previews

Hover over an open app and see its windows before you pick one. Click a window to go to it, or the × to close it.

<img src="docs/previews.png" width="100%" alt="Thumbnails of three browser windows above the app island">

### Everything in one panel

<table>
<tr>
<td width="50%"><img src="docs/quick-panel.png" alt="Panel with network, Bluetooth, devices, volume, brightness and battery"></td>
<td width="50%"><img src="docs/sound.png" alt="Sound page with three outputs and the volume of each app"></td>
</tr>
<tr>
<td valign="top"><b>Quick panel.</b> Network, Bluetooth with the battery level of your devices, volume, brightness and battery. One click connects your headphones.</td>
<td valign="top"><b>Sound.</b> Switch between speakers, headphones and TV, and set the volume of each app separately. Click an app's icon to mute it.</td>
</tr>
</table>

### Eight ready-made styles

<table>
<tr>
<td align="center" width="50%"><img src="docs/style-liquid-glass.png" alt=""><br>Liquid glass</td>
<td align="center" width="50%"><img src="docs/style-rectangular.png" alt=""><br>Rectangular</td>
</tr>
<tr>
<td align="center"><img src="docs/style-large-dock.png" alt=""><br>Large dock</td>
<td align="center"><img src="docs/style-crystal.png" alt=""><br>Crystal</td>
</tr>
<tr>
<td align="center"><img src="docs/style-frosted.png" alt=""><br>Frosted</td>
<td align="center"><img src="docs/style-night.png" alt=""><br>Night</td>
</tr>
<tr>
<td align="center"><img src="docs/style-aurora.png" alt=""><br>Aurora</td>
<td align="center"><img src="docs/style-compact.png" alt=""><br>Compact</td>
</tr>
</table>

### Make it yours

<table>
<tr>
<td width="50%"><img src="docs/settings-glass.png" alt="Glass and color tab, with transparency, blur, refraction, edge shine, shadow and colors"></td>
<td width="50%"><img src="docs/settings-automatic.png" alt="Automatic tab, with one style for the day and another for the night"></td>
</tr>
</table>

- **Glass:** transparency, blur, refraction, edge shine, shadow and color.
- **Icons:** size, spacing and how much they grow under the mouse, up to 300%.
- **Items:** show only what you use on each island.
- **Presets:** save up to 8 looks of your own. You can export one to a `.lucid` file and send it to a friend.
- **Automatic:** one style for the day and another for the night, or glass that takes the color of your wallpaper.
- **Languages:** English, Portuguese and French. It starts in the language of your Windows, and you can change it at any time.

Every change shows up right away and is saved.

### One-click updates

<table>
<tr>
<td width="50%"><img src="docs/update-tray.png" alt="The tray panel with a row that says Version 2.4.0 is available, click to update. The tray arrow has a blue dot."></td>
<td width="50%" valign="top">

**No nagging.** When a new version comes out you get one small notice, and a blue dot stays on the tray arrow until you update.

**One click.** LucidIsland downloads the new version, checks the file, takes the place of the old one and reopens. Your settings stay as they are.

**Never during a game.** It does not check or restart while something is in full screen.

**A way back.** If the new version does not open, the one you had comes back by itself.

</td>
</tr>
</table>

You can turn the notices off, or check whenever you want, in the **System** tab. If you have version 2.3.0 or older, download the latest one [by hand](#download) once. From then on it is one click.

### Made for gaming

LucidIsland notices what is on your screen and uses only what it needs.

<img src="docs/settings-system.png" width="100%" alt="System tab, with updates, real-time glass, frames per second, battery saving and Lite mode">

| Situation | What it does |
| --- | --- |
| Normal use | Redraws only when something changes behind the glass, at about 30 frames per second |
| Real-time glass (optional) | Follows the windows that pass behind the bar at the speed you choose, up to your display's maximum |
| Windowed game, or Lite mode turned on | Freezes the glass and limits animations to 60 frames per second |
| Full-screen game | Disappears from that monitor, stops drawing there and gives memory back |

Real-time glass is in the **System** tab and starts turned off. It only works while something is moving behind the bar, and it can pause by itself when your laptop is on battery.

In our tests, with a full-screen program open, it used less than 10 ms of processor time in 10 seconds and about 50 MB of memory. This was measured on Wine, so your numbers may differ.

## Mouse shortcuts

| Where | Action | Result |
| --- | --- | --- |
| App | Click | Opens it, brings it to the front or minimizes it |
| App | Middle click, or <kbd>Shift</kbd> + click | Opens another window |
| App | Right click | Lists its windows, opens another one or closes them |
| Thumbnail | Middle click | Closes the window |
| Volume | Middle click | Mutes or unmutes |
| Time | Click | Opens the calendar |
| Calendar | Mouse wheel, or <kbd>←</kbd> <kbd>→</kbd> | Changes the month |
| Right island | Right click | Opens the LucidIsland menu |

## FAQ

<details>
<summary><b>How do I close it?</b></summary>
<br>

Right-click the island on the right and choose **Quit LucidIsland**. The Windows taskbar comes back right away. If LucidIsland crashes or is forced to close, a tiny watchdog process brings the taskbar back.

</details>

<details>
<summary><b>How do I remove it completely?</b></summary>
<br>

Turn off **Start with Windows** in the System tab, quit LucidIsland and delete the `.exe`. Your settings are in `%APPDATA%\LucidIsland`, and you can delete that folder too. If you used a version from when the app was called Ilhas, there is also an old copy in `%APPDATA%\Ilhas`.

</details>

<details>
<summary><b>Why don't the islands show up in my screenshots?</b></summary>
<br>

The glass needs to see what is behind it, so the islands are left out of every screen capture. If you want them to appear, turn on **Show in screenshots** in the System tab. The glass will then use only your wallpaper as its background.

</details>

<details>
<summary><b>Does it send any of my data?</b></summary>
<br>

No. Once a day LucidIsland asks GitHub for the number of the latest version, and it sends nothing about you or your computer. As with any website, GitHub can see your IP address. You can turn this off in the System tab, and then it does not connect to the internet unless you click **Check now** or update. Your settings stay on your computer.

</details>

<details>
<summary><b>What can't it do yet?</b></summary>
<br>

- The islands always sit at the bottom of the screen.
- On a second monitor, the Start button opens the Start menu wherever Windows decides, which may be the main display.
- Switching the sound output relies on an internal part of Windows that has no official documentation. A Windows update could break it.

</details>

## Build

On Linux or WSL:

```sh
sudo apt install g++-mingw-w64-x86-64
sh build.sh
```

You get a single `LucidIsland.exe` with no extra DLLs. The build is reproducible: the same source and the same compiler version always give the same file.

### How it works

It is C++17 on top of the Windows API, with no framework. The glass is computed on the CPU, only for the area of the islands:

```mermaid
flowchart LR
    A[Background behind the island] --> B[Blur] --> C[Edge refraction] --> D[Color, shine and shadow] --> E[Icons and text] --> F[Screen]
```

<details>
<summary><b>What each file does</b></summary>
<br>

| File | Contents |
| --- | --- |
| `main.cpp` | Islands, monitors, panels, calendar, automatic style and main loop |
| `glass.cpp`, `glass.h` | Glass engine |
| `ui.h` | Settings window |
| `lang.h` | Text in every language |
| `cfg.h` | Settings and ready-made styles |
| `update.h` | New version notice and one-click update |
| `peek.h` | Window previews |
| `mix.h` | Sound output and per-app volume |
| `bt.h` | Bluetooth |
| `dup.h` | GPU screen capture, used by real-time glass |
| `sys.h` | Network, volume, brightness and battery |
| `apps.h`, `tray.h` | Pinned apps, open windows and tray |
| `text.h`, `icons.h`, `common.h` | Text, drawings and shared helpers |

</details>

## Found a problem?

Open an [issue](../../issues) saying what happened and which Windows version you have, with a photo of the screen if you can. Ideas are welcome too. If the problem is about security, please [report it privately](SECURITY.md) instead.

---

<sub>The images show LucidIsland running on Wine with sample apps, windows and devices. The cursor and the contents of the thumbnails were added in editing. This is an independent project, not affiliated with Microsoft. Windows is a trademark of Microsoft.</sub>
