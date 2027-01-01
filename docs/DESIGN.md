# How it is put together

One program does everything. Without options it is the bar with its panels. `--files FOLDER` is a folder window and `--tasks` the task
manager, each in a process of its own, so that one that fails takes nothing with it.

## Two halves

- **`app/*.blood`** decides: what is open, what is drawn where, what a click does. This is where new behaviour belongs, with tests beside it in
  `*_tests.blood`.
- **`app/native/*.c`** draws, listens to the keyboard, and tells screen readers what is on the screen. Each file covers one subject and says so
  in its first lines. It used to do much more: the program is being moved to Blood step by step.

`app/main.blood` lists what the windows and panels may ask for, as services that a function has to name with `needs`. Behind most of them
stands a function with `@export` in another `.blood` file, behind the others one in C.

## Windows, called from Blood

`os.blood` lists the functions of Windows that several files use, with what goes with them: texts for Windows, the registry, threads, and
objects of COM. A file that needs more of them lists its own. New ones have to stand in `package.blood`, too.

- **What is kept between two calls** lies in one of the places of `native/cells.c`, reached with `smooth.os.with`. Only one thread is at a
  place at a time, so what is done there has to be short. The value is written down as bytes and read again each time, as its `impl` of
  `smooth.os.Kept` says, so what grows large gets a place of its own. The `std.hot` boxes of Blood 0.0.25 would do without that, but the
  first one sets 4 MB aside in each program.
- **An address given to Windows** only holds for as long as its value is in use. Blood frees a value after its last use, so one that Windows
  still reads needs `defer smooth.os.keep(value)`.
- **Windows calls back** into functions with `@c_fn`. `files.blood` and `look.blood` make objects of COM from a table of such functions in
  memory of Windows, to be told how far an operation or the player is. A window or a hook can be called again while it waits for Windows, and
  `smooth.os.with` must not be held then. So these keep single numbers with `smooth.os.note` and `smooth.os.put_note`, each of which is
  read or written at once.
- **Pictures** are large, so they stay in memory of Windows, and only their address goes from `picture.blood` over `shown.blood`, which keeps
  those that can be seen, to the drawing.
- Work that can take long runs on a thread of its own, such as `watch.blood` (app history and rules) for as long as the bar runs, or
  `find.blood`, `gather.blood` and `fetched.blood` for one job. A thread that has allocated keeps a megabyte until it ends, so one that would
  only wait should end and be started again, as in `home_read.blood` and `quick_read.blood`.

The subjects: `disk` (reading and writing files, going through folders), `system` (names of programs, drives), `store` (what is kept in
files of our own), `apps` (open windows, pins, colours), `computer` (battery, network, load), `process`, `measure`, `acts` and `starts`
(the task manager), `shell` (starting things, tools), `tray`, `taskbar`, `tone`, `front` (screen time), `zones`, `pages` (the internet) and
`swap` (updates). `zip.blood`, `inflate.blood` and `deflate.blood` (archives) are built on `disk`. For the folder window there are `files`
(copying, moving, deleting, undo), `paste`, `bin`, `far` (the network, administrator, details of a file), `shown` (thumbnails) and `look` (the
look with the space bar, and the player in a process of its own); for the bar `copied` (what the clipboard held), `deskview` (the icons of the
desktop) and `language`.

What the bar shows of other programs: `icons`, `peek` (live previews and name labels), `sound` (volume, outputs, the wave), `quick_read`
(Wi-Fi, Bluetooth, brightness, power mode), `home_read` (music and notifications, over `runtime`, the newer half of Windows), `turn_keys`
(Alt+Tab), `desk_menu` (the right mouse button on the desktop), `drag` (files dragged in and out) and `pick` (the colour picker). `window` has
what all that make a window of their own need.

An archive or a page from the internet may hold anything, so what comes from there is checked before it is used.

## Drawing

`native/layer.c` is the whole drawing layer: windows painted in software, shown by the compositor of Windows, with `glass.c` for the blurred
background. It was written for this program because it starts faster and needs less memory than a general toolkit.

`native/glide.c` keeps the picture that a bar shows. Blood always paints the whole bar as it will be in the end, and tells which shape is which.
The steps from the old picture to the new one are made there, and size, place and picture reach Windows together.

## Rules

- **Rest means rest.** No timer runs while nothing moves. News come from Windows as messages.
- **Never wait on the window's thread** for a disk, the network or another program. Such work has a thread of its own and sends a message.
- **Only lent, never taken.** Keys and folders belong to the program while it runs. What was there before is kept and comes back.
- **No setting of Windows changes** unless the user switched exactly that on.

## Where things are

| | |
|---|---|
| Settings, to-dos, kept copies | `%LOCALAPPDATA%\Bloody Smooth`, plain text files |
| Translations | `app/words`, one line for each text, made into `words_table.blood` by `bench/words.js`, and put in place by `tongue.blood` |
| Trying without touching anything | the `BLOODY_SMOOTH_HOME` folder, and `BLOODY_SMOOTH_TEST_*` for made-up weather, music, calendars and releases |
