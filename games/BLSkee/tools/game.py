"""BLSkee: what CHGame's shared tools need to know (schema: CHGame tools/gamecfg.py)."""

TESTS = {
    "test_skee": dict(sources=["tools/tests/test_skee.cpp", "Skee.cpp", "src/kit/Phys.cpp", "src/kit/Fix.cpp"],
                      opt="-O1", args="filter"),
}
QUICK_ARGS = []

# Nothing here calls attachInterrupt(): leave the core's external-interrupt
# module out (about 450 B on both boards).
DEFINES = ["EXTI_MODULE_DISABLED"]

# The profile script needs `chgame run -D CHGAME_PROFILE=1`.
SKIP_SCRIPTS = ("prof",)
