"""BLPong: what CHGame's shared tools need to know (schema: CHGame tools/gamecfg.py)."""

TESTS = {
    "test_pong": dict(sources=["tools/tests/test_pong.cpp", "Pong.cpp", "src/kit/Fix.cpp"],
                      opt="-O1", args="filter"),
}
QUICK_ARGS = []

# Nothing here calls attachInterrupt(): leave the core's external-interrupt
# module out (about 450 B on both boards).
DEFINES = ["EXTI_MODULE_DISABLED"]
