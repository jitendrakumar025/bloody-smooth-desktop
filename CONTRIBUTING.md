# Changing Bloody Smooth

Read [docs/DESIGN.md](docs/DESIGN.md) first. It is short.

## Building

You need Windows 11, and:

- [Git for Windows](https://git-scm.com/download/win), whose Git Bash runs the scripts,
- Visual Studio 2022 or its Build Tools with *Desktop development with C++* and *C++ Clang tools*. [LLVM](https://releases.llvm.org) in its usual
  folder does as well as those Clang tools.

```
bash setup.sh                         gets Blood 0.0.25 into .tools, only once
bash build.sh                         makes out/bloody-smooth.exe
out/bloody-smooth.exe --try           runs it with settings of its own and without taking keys
out/bloody-smooth.exe --quit          ends it
```

`env.sh` finds the tools. Set `BLOOD_HOME` or `BLOOD_CC` before to use others. The version of Blood is fixed because the language still changes.

## Before you send a change

```
. ./env.sh && cd app && blood check --all-errors && blood test
```

- A bug that can be tested gets a test that failed before.
- Nothing may run while nothing happens. After a change to timers, look at the processor time of an idle bar.
- Quitting has to give everything back to Windows.
- A change that is seen comes with a picture, dark and light.
- Texts go through `smooth.t("…")`. After new ones run `node bench/words.js new`, add the line to every file in `app/words`, and run
  `node bench/words.js`.

## The scripts in `bench`

`drive_*.ps1` use the program with the real mouse and keyboard on throwaway files. Leave the computer alone while one runs. They stop when
somebody moves the mouse. `compare.ps1` and `*_time.ps1` measure. `pictures.ps1` and `chart.ps1` make the pictures of the README.
Those that compare expect the other program in `.tools/original`. `with_blood.sh NAME` builds and runs one of the C tests there together with
the Blood files it needs, such as `watch_test` or `bin_test`.

## Making a release

1. Set the version in `app/package.blood` and `VERSION` in `app/update.blood`, and write it into [CHANGELOG.md](CHANGELOG.md).
2. Test, build, and try the build.
3. Publish that very file as `bloody-smooth.exe` in a release with the tag `vX.Y.Z`, not as a pre-release. Running copies find it within a day.

For the Microsoft Store, `bash store/pack.sh` makes the package out of `out/bloody-smooth.exe`. The name and publisher in `store/identity.txt` are those of Partner Center, and [store/LISTING.md](store/LISTING.md) has the texts.

## Licence

What you send in is under GPL-3.0, like the rest.
