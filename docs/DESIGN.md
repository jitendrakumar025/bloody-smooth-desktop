# How it is put together

One program does everything. Without options it is the bar with its panels. `--files FOLDER` is a folder window and `--tasks` the task
manager, each in a process of its own, so that one that fails takes nothing with it.

## Two halves

- **`app/*.blood`** decides: what is open, what is drawn where, what a click does. This is where new behaviour belongs, with tests beside it in
  `*_tests.blood`.
- **`app/native/*.c`** talks to Windows. Each file covers one subject and says so in its first lines. `app/main.blood` lists every function that
  Blood may call there, as services that a function has to name with `needs`.

Logic belongs in Blood, also when it runs on a thread that C has made. C then calls a function with `@export`, such as `sb_page_read` in
`fetched.blood`, which reads what `native/fetch.c` has loaded. Such a function keeps nothing between two calls, so any thread may call it.

Files are reached through `disk.blood`: a few small calls of `native/disk.c` to read, to write and to go through a folder. `zip.blood`,
`inflate.blood` and `deflate.blood` (archives) and `find.blood` (search and sizes) are built on it and run on threads that `native/zip.c` and
`native/find.c` make. An archive or a page from the internet may hold anything, so what comes from there is checked before it is used.

Small questions to Windows, such as a value of the registry, a drive or the name of a program, go through `system.blood` and
`native/system.c`. On it stand `bin.blood` (the Recycle Bin), `uses.blood` (who uses the microphone), `opens.blood` (folders open here
instead of in Explorer) and `gather.blood` (apps, games and files for Start).

`watch.blood` is different: it is one function that runs as long as the bar does, on a thread of `native/watch.c`. It keeps the app history and
the rules in its own variables, so nothing has to be shared between threads.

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
