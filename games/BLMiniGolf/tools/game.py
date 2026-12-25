"""BLMiniGolf: what CHGame's shared tools need to know (schema: CHGame tools/gamecfg.py)."""

TESTS = {
    "test_golf": dict(sources=["tools/tests/test_golf.cpp", "Golf.cpp", "Holes.cpp", "src/kit/Phys.cpp",
                               "src/kit/Fix.cpp"],
                      opt="-O1", args="none"),
}
QUICK_ARGS = []

# Nothing here calls attachInterrupt(): leave the core's external-interrupt
# module out (about 450 B on both boards).
DEFINES = ["EXTI_MODULE_DISABLED"]

# The profiler scripts need their own build (chgame run -D CHGAME_PROFILE=1 ...).
SKIP_SCRIPTS = ("device_", "prof")
