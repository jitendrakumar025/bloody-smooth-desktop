# Makes the package for the Microsoft Store out of a built program: "bash store/pack.sh [PROGRAM]" makes out/store/bloody-smooth-X.Y.Z.msix.
# Without a program it takes out/bloody-smooth.exe. It needs makeappx and makepri of the Windows SDK. The Store signs the package.
cd "$(dirname "$0")/.." || exit 1
EXE="${1:-out/bloody-smooth.exe}"
[ -f "$EXE" ] || { echo "$EXE is missing. Run: bash build.sh"; exit 1; }
KIT=$(ls -d "/c/Program Files (x86)/Windows Kits/10/bin/"10.*/x64 2> /dev/null | sort -V | tail -1)
[ -x "$KIT/makeappx.exe" ] && [ -x "$KIT/makepri.exe" ] || { echo "The Windows SDK is missing."; exit 1; }
of() { sed -n "s/^$1=//p" store/identity.txt | tr -d '\r'; }
V=$(sed -n 's/^ *version: "\(.*\)"$/\1/p' app/package.blood)
T=out/store/package
rm -rf out/store/package
mkdir -p $T/images
cp "$EXE" $T/bloody-smooth.exe && cp store/images/*.png $T/images/ && cp LICENSE $T/LICENSE.txt || exit 1
# The first language is the one for everybody else.
LANGS=$(for l in en-US $(ls app/words | sed 's/\.txt$//' | grep -v '^en$'); do echo "    <Resource Language=\"$l\" />"; done)
NAME=$(of Name) PUBLISHER=$(of Publisher) PUBLISHER_NAME=$(of PublisherDisplayName) VERSION=$V LANGUAGES=$LANGS node -e '
const fs = require("fs")
const plain = s => s.replace(/&/g, "&amp;").replace(/"/g, "&quot;").replace(/</g, "&lt;")
const s = fs.readFileSync("store/AppxManifest.xml", "utf8").replace(/@([A-Z_]+)@/g, (_, n) => n === "LANGUAGES" ? process.env[n] : plain(process.env[n] || ""))
fs.writeFileSync(process.argv[1], s)' $T/AppxManifest.xml || exit 1
export MSYS2_ARG_CONV_EXCL='*'
# The list of pictures in their sizes.
"$KIT/makepri.exe" createconfig /cf out/store/pri.xml /dq en-US /o > /dev/null || exit 1
# All sizes go into one list, not into packages of their own.
node -e 'const fs = require("fs"), f = process.argv[1]; fs.writeFileSync(f, fs.readFileSync(f, "utf8").replace(/<packaging>[^]*?<\/packaging>/, ""))' out/store/pri.xml
"$KIT/makepri.exe" new /pr out/store/package /cf out/store/pri.xml /mn out/store/package/AppxManifest.xml /of out/store/package/resources.pri /o > out/store/pri.log || { cat out/store/pri.log; exit 1; }
"$KIT/makeappx.exe" pack /d out/store/package /p "out/store/bloody-smooth-$V.msix" /o > out/store/pack.log || { tail -20 out/store/pack.log; exit 1; }
ls -l "out/store/bloody-smooth-$V.msix"
