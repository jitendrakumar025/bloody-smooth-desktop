# Source this in Git Bash: it finds Blood and Clang for building. ".tools" is where setup.sh puts Blood.
# Set BLOOD_HOME or BLOOD_CC first to use others.
ROOT=$(cd "$(dirname "${BASH_SOURCE[0]:-$0}")" && pwd)
export PATH="${BLOOD_HOME:-$ROOT/.tools/Blood}/bin:$PATH"
if [ -z "$BLOOD_CC" ]; then
    for c in "$ROOT/.tools/llvm/bin/clang.exe" "/c/Program Files/LLVM/bin/clang.exe" "/c/Program Files/Microsoft Visual Studio/2022/"*/VC/Tools/Llvm/x64/bin/clang.exe; do
        [ -x "$c" ] && { BLOOD_CC=$(cygpath -m "$c"); break; }
    done
fi
export BLOOD_CC
# For a computer without Visual Studio's C++ libraries: others can be put into .tools/crt-static.
if [ -d "$ROOT/.tools/crt-static" ]; then
    kit=$(ls -d "/c/Program Files (x86)/Windows Kits/10/Lib/"10.* | sort -V | tail -1)
    export LIB="$(cygpath -w "$ROOT/.tools/crt-static");$(cygpath -w "$kit/ucrt/x64");$(cygpath -w "$kit/um/x64")" MSYS2_ENV_CONV_EXCL=LIB
fi
