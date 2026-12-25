"""Check the kit's 64-bit division (Fix.h div64, mulDiv) against the compiler's.

    python tools/tests/fixmath.py

Builds libraries/CHBalls/src/Fix.cpp for the PC under UBSan (as the games'
host tests do: `python -m ziglang c++`, or $CXX) and compares a few million
random and edge cases with plain int64_t arithmetic.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
TEST = r'''
#include <cstdint>
#include <cstdio>
#include "Fix.h"
static uint64_t s = 88172645463325252ull;
static uint64_t rnd() { s ^= s << 13; s ^= s >> 7; s ^= s << 17; return s; }
static long bad = 0, n = 0;
static void div(int64_t a, int32_t d) {
    if (!d) { n++; if (fix::div64(a, d) != 0) bad++; return; }
    if (a == INT64_MIN) return;
    int64_t q = a / d;
    if (q > INT32_MAX || q < -(int64_t)INT32_MAX) return;      // the result does not fit: not promised
    n++;
    int32_t r = fix::div64(a, d);
    if (r != (int32_t)q && bad++ < 10) printf("div64(%lld, %d) = %d, not %lld\n", (long long)a, (int)d, (int)r, (long long)q);
}
int main() {
    const int32_t edge[] = { 0, 1, -1, 2, -2, 3, -3, 255, 256, 65535, 65536, -65536, 16384, INT32_MAX, -INT32_MAX, INT32_MIN };
    for (int32_t a : edge) for (int32_t b : edge) for (int32_t d : edge) {
        div((int64_t)a * b, d);
        div((int64_t)a * b + 1, d);
        div((int64_t)a * b - 1, d);
    }
    for (long i = 0; i < 3000000; i++) {
        int32_t a = (int32_t)(rnd() >> (32 + rnd() % 31)), b = (int32_t)(rnd() >> (32 + rnd() % 31));
        int32_t d = (int32_t)(rnd() >> (32 + rnd() % 31));
        if (rnd() & 1) a = -(a == INT32_MIN ? 0 : a);
        if (rnd() & 1) d = -(d == INT32_MIN ? 1 : d);
        int64_t p = (int64_t)a * b;
        div(p, d);
        int64_t q = d ? p / d : 0;
        if (q <= INT32_MAX && q >= -(int64_t)INT32_MAX) { n++; if (fix::mulDiv(a, b, d) != (int32_t)q) bad++; }
    }
    printf("%ld cases, %ld wrong\n", n, bad);
    return bad ? 1 : 0;
}
'''

if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        src, exe = Path(tmp) / "fixmath.cpp", Path(tmp) / "fixmath.exe"
        src.write_text(TEST, encoding="utf-8")
        kit = ROOT / "libraries" / "CHBalls" / "src"
        cxx = [os.environ["CXX"]] if os.environ.get("CXX") else [sys.executable, "-m", "ziglang", "c++"]
        subprocess.run([*cxx, "-std=c++17", "-O1", "-fsanitize=undefined", "-fno-sanitize-recover=undefined", f"-I{kit}",
                        str(src), str(kit / "Fix.cpp"), "-o", str(exe)], check=True)
        sys.exit(subprocess.run([str(exe)]).returncode)
