# Gets the version of Blood that this program is built with and puts it into .tools. About 120 MB, only once.
cd "$(dirname "$0")" || exit 1
V=0.0.25 SUM=5a1b0c39c73243f5371d05e60f9f9880255f1d8e3b5069a86c4c77f4bf81b914
[ -x .tools/Blood/bin/blood.exe ] && { echo "Blood is already there."; exit 0; }
mkdir -p .tools/new && cd .tools/new || exit 1
curl -fL -o blood.zip "https://github.com/anomalyco/blood/releases/download/v$V/blood-$V-windows-x86_64.zip" || exit 1
echo "$SUM  blood.zip" | sha256sum -c - || { rm blood.zip; exit 1; }
# The tar of Windows reads ZIP files. Not every Git Bash has unzip.
mkdir -p files && "$(cygpath "$SYSTEMROOT")/System32/tar.exe" -xf blood.zip -C files || exit 1
B=$(find files -name blood.exe -path '*bin*' | head -1)
[ -n "$B" ] || { echo "The archive looks different than expected."; exit 1; }
mv "$(dirname "$(dirname "$B")")" ../Blood && cd .. && rm -r new && echo "Blood $V is ready."
