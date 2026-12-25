TESTS = {
    "test_sports": dict(sources=["tools/tests/test_sports.cpp", "src/sports/Sports.cpp", "src/kit/Fix.cpp"], opt="-O1", args="filter"),
}
QUICK_ARGS = []

# Nothing here calls attachInterrupt(): leave the core's external-interrupt
# module out (about 450 B on both boards).
DEFINES = ["EXTI_MODULE_DISABLED"]

# The profiler script needs its own build (chgame run -D CHGAME_PROFILE=1 ...).
SKIP_SCRIPTS = ("prof",)
