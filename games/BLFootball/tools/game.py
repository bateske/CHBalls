"""BLFootball: what CHGame's shared tools need to know (schema: CHGame tools/gamecfg.py)."""

TESTS = {
    "test_game": dict(sources=["tools/tests/test_game.cpp", "Game.cpp"], opt="-O1", args="pass"),
}
QUICK_ARGS = ["--quick"]

# Nothing here calls attachInterrupt(): leave the core's external-interrupt
# module out (about 450 B on both boards).
DEFINES = ["EXTI_MODULE_DISABLED"]
