"""Silver Circuit. The release includes a prebuilt, tested 19-table card.

The unused external-interrupt peripheral is excluded just as in the current
CHPin engine. CHGame input and SD/LCD DMA do not use attachInterrupt.
"""
DEFINES = ["EXTI_MODULE_DISABLED"]
CARD = dict(scripts="", file="sdcard/PNSILVER.DAT")
TESTS = {
    "test_restored_physics": dict(
        sources=["tools/tests/test_restored_physics.cpp", "Rules.cpp", "Machine.cpp", "src/kit/Fix.cpp"],
        defines=["CHTEST"], opt="-O1", args="none"),
    "test_cycles": dict(
        sources=["tools/tests/test_cycles.cpp", "Rules.cpp", "Machine.cpp", "src/kit/Fix.cpp"],
        defines=["CHTEST"], opt="-O2", cwd="game", args="none"),
    "test_rules": dict(
        sources=["tools/tests/test_rules.cpp", "Rules.cpp", "Machine.cpp", "src/kit/Fix.cpp"],
        defines=["CHTEST"], opt="-O1", cwd="game", args="none"),
}
QUICK_ARGS = []
SIM_TESTS = []
SKIP_SCRIPTS = ()
