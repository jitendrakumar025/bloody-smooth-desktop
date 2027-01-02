# Changes

## 0.41.0

- New: a right click in the side pane of the folder window opens a menu. Pinned folders and files can be unpinned from Quick access there, and frequent folders and drives can be pinned.
- New: "Pin to Quick access" and "Unpin from Quick access" in the right-click menu of a folder or file in the list.
- New: the program can be packed for the Microsoft Store (`store/pack.sh`). The copy from there gets its new versions from the Store, starts with Windows through the list that Windows keeps, and leaves out "Replace File Explorer" and changes that need an administrator. Nothing changes in the program from GitHub.
- New: a page that says what the program keeps and what it sends, [docs/privacy.html](docs/privacy.html).

## 0.40.0

- New: panels open and close in the way of windows on a Mac. The whole panel grows out of its island, fades in and settles softly, and goes back into it when it closes. Nothing is cut off on the way any more.
- Fixed: the blurred glass stayed behind while a panel opened or the bar moved, and then jumped to its place. It now moves together with the picture.
- Smoother: every movement goes one even step each time the screen is drawn, also while the mouse moves.
- Smoother: a bar that hides by itself starts and stops softly.
- Smoother: a panel that is opened again while it closes turns around where it is.

## 0.39.1

- Fixed: with the taskbar of Windows hidden, a right click on a tray icon made that taskbar flash up, and the menu of the icon could need several clicks. The menu now opens with the first click, and the taskbar stays out of sight.
- Fixed: Shift+Delete in the folder window deletes for good, past the Recycle Bin. It asks first.
- New: "Menu of Windows" in the right-click menu of files and folders, or Shift+right click, opens the full menu of Windows with the entries of other programs, such as 7-Zip or NanaZip.
- New: a right click on an app in Start offers Open, Run as administrator, Open file location, Pin to bar and Uninstall.
- Fixed: the Wi-Fi page kept saying that it was looking for networks when Windows does not let apps see them. It now says so and leads to the location setting that allows it.

## 0.39.0

- Changed: drawing the windows and all in them, the blurred glass, gliding, the keyboard shortcuts and the names for screen readers are now written in Blood instead of C. This is the last step of moving the program to Blood: no C is left in it.
- Faster: lines in charts, and filled shapes.
- Fixed: icons in a list that is scrolled could be painted a little too high.

## 0.38.0

- Changed: the icons of the bar, live previews, name labels, the volume, the quick settings, music and notifications, Alt+Tab, the menu of the desktop, the colour picker and dragging files are now written in Blood instead of C. This is the sixth step of moving the program to Blood. What is left in C draws the windows, listens to the keyboard and talks to screen readers.

## 0.37.0

- Changed: copying, moving and deleting files with undo, network folders, thumbnails, the look into a file with the space bar, kept copies, the icons of the desktop and the choice of the language are now written in Blood instead of C. This is the fifth step of moving the program to Blood, and with it more than another third of the C code is gone.

## 0.36.0

- Changed: the task manager, updates, tray icons, hiding the taskbar of Windows, and all that the bar asks of Windows, such as open windows, pinned apps, battery and network, are now written in Blood instead of C. They call Windows directly. This is the fourth step of moving the program to Blood, and with it a third of the C code is gone.

## 0.35.0

- Changed: the Recycle Bin, app history and the rules for apps, the lists of Start with games of Steam and recent files, the sign for microphone and camera, opening folders in Bloody Smooth instead of Explorer, and the list of wallpapers are now written in Blood instead of C. This is the third step of moving the program to Blood.
- Faster: finding your own files by name in Start and in the quick search.

## 0.34.0

- Changed: lists of folders, the search in them, folder sizes, ZIP archives, the page of GitHub and the check for updates are now written in Blood instead of C. This is the second step of moving the program to Blood.
- Faster: packing and unpacking ZIP archives, and searching a folder with all that is in it.
- Fixed: copying in another program could fail now and then, because the bar read the clipboard too early.
- Fixed: old copies out of an archive were not deleted when their paths had more than 260 letters.
- Fixed: a name in an archive with a hidden end was shown without that end.

## 0.33.0

- Changed: translated texts, the weather and calendars are now written in Blood instead of C. They do the same as before. This is the first of several steps to move the program to Blood.

## 0.32.2

- Changed: the gear in Start opens the settings of Windows. Those of Bloody Smooth are behind the gear of the home panel, and in the menu of the right mouse button on the bar.
- New: the three buttons at the bottom of Start tell their names.

## 0.32.1

- Fixed: clicks on tray icons were lost when they came quickly one after another. They now wait in line.

## 0.32.0

- New: panels grow out of the bar and go back into it, and islands glide to their new places when an app or an island comes or goes. The speed is that of *Settings → Appearance*, and nothing glides when Windows is told to show no movement.
- Fixed: for a moment, a broken picture was seen when a panel opened or closed.
- Changed: maximised windows end above the bar while it is always visible, so nothing of them is hidden behind it. This is now on for everybody. It can be switched off in *Settings → Bar*.

## 0.31.1

- The same as 0.31.0, which was published without its program file.
- Fixed: a release without a program file was called damaged.

## 0.31.0

- The source code is public, under GPL-3.0.
- New: `--try` runs the program with settings of its own and without taking keys, `--quit` ends it.
- New: the taskbar of Windows goes away while the bar runs, and comes back when it ends, also after a crash. Can be switched off in *Settings → Bar*. `--restore` brings it back by hand.
- Fixed: starting the program twice put two bars on top of each other. A newer file now takes the place of the one that runs.
- Fixed: small boxes in some music titles.
- Fixed: the first icon on the bar could stay empty after the start.

## 0.30.0

The first public version. Updates come from GitHub by themselves and can be switched off.

## Before that, in short

- 0.29: the folder window is closer to the one of Windows, with pinned folders and the side buttons of the mouse.
- 0.28: 16 languages.
- 0.27: names for screen readers.
- 0.26: app history, and rules that a program keeps.
- 0.25: folders can open here instead of in File Explorer.
- 0.20 to 0.24: undo, thumbnails, previews, ZIP archives, folder sizes, bulk rename, groups, network folders, a menu for the desktop.
- 0.17 to 0.19: the Windows key, volume keys, sizes, colours from the album cover, screenshots, calendars, Steam games.
- 0.14 to 0.16: screen time, GitHub activity, wallpaper, a bar on every screen, weather.
- 0.13: the name Bloody Smooth.
