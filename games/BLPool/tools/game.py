"""BLPool: what CHGame's shared tools need to know (schema: CHGame tools/gamecfg.py)."""

TESTS = {
    "test_pool": dict(sources=["tools/tests/test_pool.cpp", "Pool.cpp", "src/kit/Phys.cpp", "src/kit/Fix.cpp"],
                      opt="-O1", args="filter"),
}
QUICK_ARGS = []

# Nothing here calls attachInterrupt(): leave the core's external-interrupt
# module out (about 450 B on both boards).
DEFINES = ["EXTI_MODULE_DISABLED"]

# The profiler scripts need their own build (chgame run -D CHGAME_PROFILE=1 ...).
SKIP_SCRIPTS = ("device_", "prof")
