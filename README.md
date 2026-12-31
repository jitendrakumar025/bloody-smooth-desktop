<p align="center"><img src="assets/bloody-smooth-256.png" width="96" alt=""></p>
<h1 align="center">Bloody Smooth</h1>
<p align="center">A fast, light desktop for Windows 11: a glass bar, Start, quick search, a folder window and a task manager.<br>One small program, written in <a href="https://github.com/anomalyco/blood">Blood</a>.</p>
<p align="center">
  <a href="https://github.com/jitendrakumar025/bloody-smooth-desktop/releases/latest"><img src="https://img.shields.io/github/v/release/jitendrakumar025/bloody-smooth-desktop?label=download&color=c2263b" alt="Latest release"></a>
  <a href="https://github.com/jitendrakumar025/bloody-smooth-desktop/actions/workflows/build.yml"><img src="https://github.com/jitendrakumar025/bloody-smooth-desktop/actions/workflows/build.yml/badge.svg" alt="Build"></a>
  <img src="https://img.shields.io/badge/Windows%2011-x64-5aa8ff" alt="Windows 11, x64">
  <a href="LICENSE"><img src="https://img.shields.io/badge/licence-GPL--3.0-35d6b4" alt="GPL-3.0"></a>
</p>

![The home panel above the bar, with music, a timer, to-dos and a calendar](docs/images/bloody-smooth-social.png)

Bloody Smooth is a new program after the idea of [smooth-desktop](https://github.com/laroping/smooth-desktop), which is written in Rust.
It has the same kind of bar, panels and windows, starts faster and needs less memory. No browser engine, no service, no account.

## Speed and memory

![Bars that compare Bloody Smooth 0.31.0 with smooth-desktop 1.0.0](docs/images/comparison.png)

| | Bloody Smooth 0.31.0 | smooth-desktop 1.0.0 |
|---|---|---|
| Folder window appears | **89 ms** | 378 ms |
| Folder window finished | **215 ms** | 463 ms |
| Memory, bar | **16.8 MB** | 30.7 MB |
| Memory, folder window | **9.0 MB** | 11.7 MB |
| Program file | **2.5 MB** | 10.3 MB |
| Processor at rest, bar | 0.03 % | 0.03 % |

Measured on 30 December 2026 on one laptop (Intel Core i5-1235U, 16 GB, Windows 11). Times are the median of 10 starts, taken in turns.
Memory is private memory at rest. Not counted is the small second process that brings the taskbar of Windows back after a crash (4.3 MB). Other computers give other numbers, and newer versions of smooth-desktop were not measured. `bench/compare.ps1`
is the script.

## See it

| | |
|---|---|
| ![Start with pinned apps](docs/images/start-dark.png) **Start**: apps, files, sums and the web | ![Quick search with the answer to a sum](docs/images/search-dark.png) **Quick search**: `Alt`+`Space` in any program |
| ![A folder of pictures](docs/images/files-dark.png) **Folder window**: tabs, previews, ZIP archives, undo | ![The performance page of the task manager](docs/images/tasks-dark.png) **Task manager**: processes, performance, history, rules |
| ![The list of what was copied](docs/images/clips-dark.png) **What you copied**: `Win`+`V` | ![Quick settings](docs/images/quick-dark.png) **Quick settings**: Wi-Fi, sound, brightness, power |
| ![The settings](docs/images/settings-dark.png) **Settings**: every change applies at once | ![The home panel in the light theme](docs/images/home-light.png) **Light theme** |

The names, music, weather and files in the pictures are made up.

## What it does

- **Bar** with your apps, clock, weather, music, memory, processor, disk, network, screen time and GitHub activity, on every screen, at the
  bottom or at the top. It can hide by itself, and its parts can be rearranged.
- **Home panel** with the music, a timer and focus time, to-dos, things you copied or dropped there, notifications and a calendar.
- **Start and quick search** for apps, files, settings, Steam games, sums and the web.
- **Folder window** with tabs, pinned folders, groups, previews with `Space`, ZIP archives, folder sizes, bulk rename, network folders and undo.
- **Task manager** with processes, performance, app history, startup, users, services, and rules that a program keeps after a restart.
- **Quick settings** with a volume for each app, brightness, power mode and a colour picker.
- **Clipboard list**, a live **Alt+Tab** switcher, a **desktop menu**, screenshots that wait in the bar.
- Dark and light theme, 16 languages, names for screen readers, updates by itself.

<details>
<summary><b>Keys</b></summary>

| Keys | |
|---|---|
| `Win` | Start and search |
| `Alt`+`Space` | quick search |
| `Win`+`E` | folder window |
| `Win`+`1`…`9` | that app on the bar, with `Shift` a new window |
| `Win`+`A` | quick settings |
| `Win`+`N` | home panel |
| `Win`+`V` | what you copied |
| `Win`+`Ctrl`+`V` | volume of each app |
| `Win`+`B` | icons beside the clock |
| `Alt`+`Tab` | windows |

Each of them can be given back to Windows in *Settings → Shortcuts*.

</details>

## Install

1. Download [`bloody-smooth.exe`](https://github.com/jitendrakumar025/bloody-smooth-desktop/releases/latest/download/bloody-smooth.exe) and put it in a folder where it can stay.
2. Start it. There is no installer.
3. To stop it, open *Settings → About → Quit*. The taskbar and the shortcuts of Windows are back at once.

The program is not signed yet, so Windows may warn at the first start. The release page shows the SHA-256 of the file.

```
bloody-smooth.exe           the real thing
bloody-smooth.exe --try     with settings of its own and without taking any keys
bloody-smooth.exe --quit    ends it
bloody-smooth.exe --restore brings the taskbar of Windows back, whatever happened
```

*Update by itself* in *Settings → About* asks GitHub for new versions and is on at first. [SECURITY.md](SECURITY.md) says what else the
program connects to.

## Good to know

- It needs Windows 11 on x64, and it is an early version. Please [open an issue](https://github.com/jitendrakumar025/bloody-smooth-desktop/issues) if something does not work.
- Most translations have not been checked by native speakers. Corrections are welcome.

## Build it yourself

In Git Bash, with Visual Studio's C++ tools and Clang installed:

```
bash setup.sh      gets the right version of Blood, about 120 MB
bash build.sh      makes out/bloody-smooth.exe
```

[CONTRIBUTING.md](CONTRIBUTING.md) has the rest, and [docs/DESIGN.md](docs/DESIGN.md) tells how the program is put together.

## Licence

[GPL-3.0](LICENSE). You may use, change and share it, and what you share stays open. Parts of others are in
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md). An independent project, not connected with Microsoft, Blood or smooth-desktop.
