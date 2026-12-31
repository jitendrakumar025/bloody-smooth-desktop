# Builds and runs one of the C tests in this folder that call code which is written in Blood: bash bench/with_blood.sh bin_test [args].
# The Blood files without a window are taken along, and the test's own main is started from Blood's.
cd "$(dirname "$0")/.." && . ./env.sh
name=$1; shift
dir=out/bench/$name
mkdir -p $dir
rm -f $dir/*.blood
for f in disk system calendar $(sed -n 's/^\/\/ Blood: //p' bench/$name.c); do cp app/$f.blood $dir/; done
native=""
for f in disk.c system.c zones.c $(sed -n 's|^// With: ||p' bench/$name.c); do cp app/native/$f $dir/; native="$native, \"$f\""; done
cat > $dir/go.c <<END
#define main test_main
#define wmain test_wmain
#include "../../../bench/$name.c"
#undef main
#undef wmain
int (*sb_keep)(char *, size_t, const char *, ...) = snprintf;
uint32_t sb_go(void) { int n; wchar_t **a = CommandLineToArgvW(GetCommandLineW(), &n); int r = test_wmain(n, a); fflush(stdout); return (uint32_t)r; }
END
cat > $dir/words.blood <<'END'
namespace smooth
/// Without the texts of the program every key stands for itself.
pub fn t(key: str) -> str { key.clone() }
END
cat > $dir/main.blood <<'END'
namespace bench
extern service Test { fn go() -> u32 = "sb_go"; }
pub fn main() -> u8 { provide { Test } { Test.go().to_u8() } }
END
cat > $dir/package.blood <<END
Package {
    name: "bench"
    entry: "bench.main"
    version: "0.0.1"
    deps: []
    ffi: .Some { value: Ffi {
        symbols: ["sb_*"]
        windows: Link {
            c_sources: ["go.c"$native]
            c_flags: ["-std=c23", "-O2", "-w", "-DUNICODE", "-D_UNICODE", "-DWIN32_LEAN_AND_MEAN", "-D_CRT_SECURE_NO_WARNINGS"]
            libs: ["user32", "gdi32", "shell32", "ole32", "uuid", "advapi32", "shlwapi", "version"]
        }
    } }
}
END
rm -f $dir/$name.exe
(cd $dir && timeout 110 blood build -o $name.exe 2>&1 | grep -v '^ok' | head -40)
[ -f $dir/$name.exe ] || { echo "not built"; exit 1; }
[ -n "$BUILD_ONLY" ] || $dir/$name.exe "$@"
