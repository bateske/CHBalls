"""BLMarble: what CHGame's shared tools need to know (schema: CHGame tools/gamecfg.py)."""

TESTS = {
    "test_marble": dict(sources=["tools/tests/test_marble.cpp", "Course.cpp", "Levels.cpp", "src/kit/Fix.cpp"],
                        opt="-O1", args="filter"),
}
QUICK_ARGS = []

# Nothing here calls attachInterrupt(): leave the core's external-interrupt
# module out (about 450 B on both boards).
DEFINES = ["EXTI_MODULE_DISABLED"]

# The profiler scripts need their own build (chgame run -D CHGAME_PROFILE=1 ...).
SKIP_SCRIPTS = ("device_", "prof")
