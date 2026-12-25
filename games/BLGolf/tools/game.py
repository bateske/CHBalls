"""BLGolf: what CHGame's shared tools need to know (schema: CHGame tools/gamecfg.py)."""
from pathlib import Path as _Path

TESTS = {
    "test_golf": dict(sources=["tools/tests/test_golf.cpp", "tools/tests/card_host.cpp", "Golf.cpp", "Course.cpp", "src/kit/Fix.cpp"],
                      opt="-O1", args="filter"),
    "test_save": dict(sources=["tools/tests/test_save.cpp", "Save.cpp", "lib/chgame/Save.cpp"],
                      includes=["lib"], defines=["CHSIM"], args="none",
                      extra_flags=["-I" + str(_Path(__file__).resolve().parent / "tests" / "save_host")]),
}
QUICK_ARGS = []


def before_tests(ctx):
    result = ctx.run(["tools/build_sd.py"])
    if result.returncode:
        raise SystemExit(result.stdout + result.stderr)

# Every simulator scene uses the same FAT reader and required data pack as
# the handheld. Missing/corrupt card cases are exercised by sd_test.py.
CARD = dict(scripts="", file="sdcard/GOLF.DAT", build=["tools/build_sd.py"])
EXTRA_TEST_SCRIPTS = ["tools/tests/test_courses.py"]
SIM_TESTS = ["tools/sd_test.py"]

# Nothing here calls attachInterrupt(): leave the core's external-interrupt
# module out (about 450 B on both boards).
DEFINES = ["EXTI_MODULE_DISABLED"]

# The profiler scripts need their own build (chgame run -D CHGAME_PROFILE=1 ...).
SKIP_SCRIPTS = ("device_", "real-prof", "water-prof")
