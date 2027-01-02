# The texts for the Microsoft Store

## Product

- Name: Bloody Smooth
- Category: Utilities & tools
- Price: free
- Privacy policy: https://jitendrakumar025.github.io/bloody-smooth-desktop/privacy.html
- Website: https://jitendrakumar025.github.io/bloody-smooth-desktop/
- Support: https://github.com/jitendrakumar025/bloody-smooth-desktop/issues

## Short description

A fast, light desktop for Windows 11: a glass bar, Start, quick search, a folder window and a task manager in one small program.

## Description

Bloody Smooth gives Windows 11 a glass bar with everything close at hand.

The bar shows your apps, the time, music, weather and the state of your PC. A panel opens from it for quick settings, notifications, a timer, to-dos and your calendar. Alt+Space searches apps, files and settings from any program.

It also has a folder window with tabs, previews, ZIP archives and bulk rename, a task manager, a list of what you copied, and a window switcher with live pictures.

While it runs, Bloody Smooth can hide the taskbar of Windows and use some of its shortcuts. You can switch each of these off in the settings. When you quit, Windows gets everything back.

There is no account, no advertising and no tracking. The source code is open under the GPL-3.0 licence: https://github.com/jitendrakumar025/bloody-smooth-desktop

An independent project, not connected with Microsoft.

## Features

- Glass bar at the bottom or top, on every screen
- Start and quick search
- Quick settings, notifications, music, timer and calendar in one panel
- Folder window with ZIP archives, previews and undo
- Task manager with app history
- Clipboard list and live window switcher
- Dark and light, in 16 languages

## Pictures

From `docs/images`: `start-dark.png`, `home-dark.png`, `search-dark.png`, `files-dark.png`, `tasks-dark.png`, `clips-dark.png`.

## Why it needs its restricted capabilities

runFullTrust: Bloody Smooth is a desktop (Win32) program. It lists and switches between open windows, draws its own bar and shows running programs, which is only possible for a desktop program.

unvirtualizedResources: Users start other programs from the bar. Those programs must write their files and settings where they always do, and not into the private area of this package. The dark mode switch in quick settings changes the setting of Windows, which also has to take effect outside of the package. The program writes its own data only to %LOCALAPPDATA%\Bloody Smooth.

## Notes for certification

No account or sign-in is needed. Start the app: a bar appears at the bottom of the screen. Click the four squares for Start, or press Alt+Space for search. Right-click an empty part of the bar for the settings.

The app hides the Windows taskbar while it runs. The user can switch this off under Settings > Bar > "Hide the taskbar of Windows". To quit, choose Settings > About > Quit; the Windows taskbar comes back at once. Nothing is installed outside of the package, no driver and no service, and the app never needs administrator rights itself. "Run as administrator" in its menus passes that request for another program to Windows, which asks the user.
