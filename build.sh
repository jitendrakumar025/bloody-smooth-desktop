# Builds the program with its icon and its name: "bash build.sh NAME" makes out/NAME.exe, without a name out/bloody-smooth.exe.
cd "$(dirname "$0")" && . ./env.sh || exit 1
N="${1:-bloody-smooth}"
command -v blood > /dev/null || { echo "Blood is missing. Run: bash setup.sh"; exit 1; }
[ -n "$BLOOD_CC" ] || { echo "Clang is missing. See CONTRIBUTING.md."; exit 1; }
mkdir -p out .tools
rm -f "out/$N.exe"
(cd app && blood check --all-errors < /dev/null && blood build -o "../out/$N.exe" < /dev/null) 2>&1 | tail -20
[ -f "out/$N.exe" ] || exit 1
[ .tools/put_icon.exe -nt bench/put_icon.c ] || "$BLOOD_CC" -std=c23 -Wall -D_CRT_SECURE_NO_WARNINGS bench/put_icon.c -o .tools/put_icon.exe -municode || { rm -f "out/$N.exe"; exit 1; }
.tools/put_icon.exe "out/$N.exe" assets/bloody-smooth.ico "$(sed -n 's/^ *version: "\(.*\)"$/\1/p' app/package.blood)" || { rm -f "out/$N.exe"; exit 1; }
