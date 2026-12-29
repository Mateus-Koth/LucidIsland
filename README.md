<div align="center">

<img src="docs/icon.png" width="96" alt="LucidIsland icon">

# LucidIsland

**The Windows 11 taskbar as two islands of glass.**

![Windows 11](https://img.shields.io/badge/Windows-11-2f7df6?style=flat-square)
![C++17](https://img.shields.io/badge/C%2B%2B-17-6a5cf5?style=flat-square)
![Single 1.1 MB file](https://img.shields.io/badge/single_file-1.1_MB-a35bf0?style=flat-square)
![No installer](https://img.shields.io/badge/installer-none-e0569b?style=flat-square)

[**Download**](../../releases/latest) · [What's new](#whats-new) · [Features](#features) · [Mouse shortcuts](#mouse-shortcuts) · [FAQ](#faq) · [Security](SECURITY.md) · [Build](#build)

<img src="docs/demo.gif" width="100%" alt="The mouse moves over the icons on the island and they grow. Thumbnails of the open windows appear. Then the volume panel opens and the sound output is switched.">

</div>

LucidIsland puts two floating islands where your taskbar used to be. The one in the middle holds your apps. The one on the right holds the tray, network, volume, battery, time and date. When music plays, a third one comes out of it. The glass really bends and blurs whatever is behind it, and changes along with it.

Your original taskbar is never modified, only hidden. Close LucidIsland and it comes back.

## Download

1. Get the `.exe` from the [latest release](../../releases/latest).
2. Open it. There is no installer and it does not ask for administrator rights.
3. Right-click the island on the right and choose **Customize…**

To open it together with Windows, turn on **Start with Windows** in the **System** tab of that window.

LucidIsland also shows up in your Start menu. Right-click it there to pin it to Start or to the taskbar, like any other app.

> [!NOTE]
> The app is not digitally signed, so Windows may say it does not recognize it. You can [check that your download is genuine](SECURITY.md#checking-your-download) or [build it yourself](#build).

## What's new

**Version 2.4** brings music to the islands. When a song starts, a drop of glass comes out of the right island and becomes the [music island](#music-island).

<img src="docs/music-stretch.gif" width="100%" alt="A drop of glass stretches out of the right island, breaks free and becomes a new island with the album cover and the name of the song. When the music stops, it goes back in.">

Also new in 2.4:

- [Drag the icons](#your-apps-in-your-order) to put your apps in the order you want, and pin or unpin them with a right click.
- The [styles](#eight-ready-made-styles) are shown on your own wallpaper before you choose one.
- The [quick panel](#everything-in-one-panel) lists only the devices that are connected now.
- The glass is about 4 times faster to draw in our tests, so the app is lighter.

**Version 2.4.1** looks for updates at the new address of this project. The full list of changes is in the [releases](../../releases).

**Version 2.3** added [one-click updates](#one-click-updates).

**Version 2.2** brought the [glass calendar](#glass-calendar) and [islands on every monitor](#islands-on-every-monitor).

## Features

### Music island

Play something and the island shows the cover, the name and small bars that move while it plays. Move the mouse over it to see the artist, the position and the buttons.

<img src="docs/music-player.png" width="100%" alt="The music island open, with the cover, the song High tide by The Lighthouses, the previous, pause and next buttons and the position bar">

It works with Spotify, browsers and any other app that tells Windows what it is playing. When the music stops, the island goes away by itself. YouTube videos are left out, so an episode does not take up your bar, and YouTube Music still shows. You can turn that off.

You choose how the island appears:

<table>
<tr>
<td width="50%"><img src="docs/music-stretch.gif" alt="The drop stretches out of the island and breaks free"></td>
<td width="50%"><img src="docs/music-jump.gif" alt="The drop jumps out of the island, falls next to it and splashes"></td>
</tr>
<tr>
<td valign="top"><b>Stretch.</b> The drop pulls away from the glass until it breaks free.</td>
<td valign="top"><b>Jump.</b> The drop jumps out, falls and splashes into place.</td>
</tr>
</table>

The options are in the **Items** tab. There you can also skip the animation, keep the music inside the right island or turn it off.

<img src="docs/settings-music.png" width="100%" alt="Items tab, with the music options: where it goes, how it starts, moving bars and hiding YouTube">

### Your apps, in your order

Hold an app and drag it to its new place. The others make room for it. Press <kbd>Esc</kbd> to give up halfway.

<img src="docs/reorder.gif" width="100%" alt="The music icon is dragged from the middle of the island to the first place and then back">

Right-click an open app and choose **Pin to taskbar** to keep it on the island. This changes only LucidIsland. The Windows taskbar stays as it was, and in the **Icons and mouse** tab you can go back to its order.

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

Plug in another monitor and it gets its own islands, sized for that screen. In the **System** tab you can choose everything, only the apps or only the clock, and whether each screen lists every app or just the ones open on it. If a game takes over one monitor, the islands on the other keep working.

### Live window previews

Hover over an open app and see its windows before you pick one. Click a window to go to it, or the × to close it.

<img src="docs/previews.png" width="100%" alt="Thumbnails of three browser windows above the app island">

### Everything in one panel

<table>
<tr>
<td width="50%"><img src="docs/quick-panel.png" alt="Panel with network, Bluetooth, two connected devices, a row for three available devices, volume, brightness and battery"></td>
<td width="50%"><img src="docs/sound.png" alt="Sound page with three outputs and the volume of each app"></td>
</tr>
<tr>
<td valign="top"><b>Quick panel.</b> Network, volume, brightness, battery and the Bluetooth devices that are connected now, with their battery level. Click the arrow to see the others, and click your headphones to connect them. Brightness only shows on a screen whose brightness Windows can change.</td>
<td valign="top"><b>Sound.</b> Switch between speakers, headphones and TV, and set the volume of each app separately. Click an app's icon to mute it.</td>
</tr>
</table>

### Eight ready-made styles

Point at a style and see it on your own wallpaper, with your own apps, before you choose. It works with Wallpaper Engine too.

<img src="docs/settings-styles.png" width="100%" alt="Styles tab. A large preview shows the bottom of the screen with the Night style on the wallpaper in use, above the eight ready-made styles.">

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
<td width="50%"><img src="docs/settings-automatic.png" alt="The Automatic section of the same tab, with one style for the day and another for the night"></td>
</tr>
</table>

- **Glass:** transparency, blur, refraction, edge shine, shadow and color.
- **Icons:** size, spacing and how much they grow under the mouse, up to 300%.
- **Items:** show only what you use on each island.
- **Presets:** save up to 8 looks of your own. You can export one to a `.lucid` file and send it to a friend.
- **Automatic:** one style for the day and another for the night, or glass that takes the color of your wallpaper. It is at the end of the **Glass and color** tab.
- **Languages:** English, Portuguese and French. It starts in the language of your Windows, and you can change it at any time.

Every change shows up right away and is saved.

### One-click updates

<img src="docs/update.gif" width="100%" alt="A small notice says that a new version is available. One click, it downloads, the islands reopen and the notice says it was updated.">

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

<img src="docs/settings-system.png" width="100%" alt="System tab, with monitors, updates, real-time glass and Lite mode">

| Situation | What it does |
| --- | --- |
| Normal use | Redraws only when something changes behind the glass, at about 30 frames per second |
| Real-time glass (optional) | Follows the windows that pass behind the bar at the speed you choose, up to your display's maximum |
| Windowed game, or Lite mode turned on | Freezes the glass and limits animations to 60 frames per second |
| Full-screen game | Disappears from that monitor, stops drawing there and gives memory back |
| Music playing | The bars move on their own, without redrawing the island. They stay still during games |

Real-time glass is in the **System** tab and starts turned off. It only works while something is moving behind the bar, and it can pause by itself when your laptop is on battery.

In our tests, with a full-screen program open, it used less than 10 ms of processor time in 10 seconds and about 50 MB of memory. This was measured on Wine, so your numbers may differ.

## Mouse shortcuts

| Where | Action | Result |
| --- | --- | --- |
| App | Click | Opens it, brings it to the front or minimizes it |
| App | Middle click, or <kbd>Shift</kbd> + click | Opens another window |
| App | Drag | Moves it to another place |
| App | Right click | Lists its windows, opens another one, closes them, pins or unpins the app |
| Thumbnail | Middle click | Closes the window |
| Music island | Middle click | Plays or pauses |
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

Turn off **Start with Windows** in the System tab, quit LucidIsland and delete the `.exe`. Delete the shortcut in the Start menu too: right-click it and choose **Open file location**. Your settings are in `%APPDATA%\LucidIsland`, and you can delete that folder too. If you used a version from when the app was called Ilhas, there is also an old copy in `%APPDATA%\Ilhas`.

</details>

<details>
<summary><b>Why don't the islands show up in my screenshots?</b></summary>
<br>

The glass needs to see what is behind it, so the islands are left out of every screen capture. If you want them to appear, turn on **Show in screenshots** in the System tab. The glass will then use only your wallpaper as its background.

</details>

<details>
<summary><b>Does it send any of my data?</b></summary>
<br>

No. Once a day LucidIsland asks GitHub for the number of the latest version, and it sends nothing about you or your computer. As with any website, GitHub can see your IP address. You can turn this off in the System tab, and then it does not connect to the internet unless you click **Check now** or update. Your settings stay on your computer. The name of the song comes from Windows and goes no further than your screen.

</details>

<details>
<summary><b>What can't it do yet?</b></summary>
<br>

- The islands always sit at the bottom of the screen.
- The music island and the drop show only on the main monitor.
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
| `music.h`, `player.h`, `gota.h` | What is playing, the music island and the drop animations |
| `scene.h` | Your wallpaper behind the style previews |
| `ui.h` | Settings window |
| `lang.h` | Text in every language |
| `cfg.h` | Settings and ready-made styles |
| `update.h` | New version notice and one-click update |
| `peek.h` | Window previews |
| `mix.h` | Sound output and per-app volume |
| `bt.h` | Bluetooth |
| `dup.h` | GPU screen capture, used by real-time glass |
| `sys.h` | Network, volume, brightness and battery |
| `apps.h`, `tray.h` | Pinned apps, their order, open windows and tray |
| `text.h`, `icons.h`, `common.h` | Text, drawings and shared helpers |

</details>

## Found a problem?

Open an [issue](../../issues) saying what happened and which Windows version you have, with a photo of the screen if you can. Ideas are welcome too. If the problem is about security, please [report it privately](SECURITY.md) instead.

---

<sub>The images show LucidIsland running on Wine with sample apps, windows and devices. The cursor and the contents of the thumbnails were added in editing. This is an independent project, not affiliated with Microsoft. Windows is a trademark of Microsoft.</sub>
