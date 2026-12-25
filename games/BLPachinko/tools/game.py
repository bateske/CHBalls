"""BLPachinko: what CHGame's shared tools need to know (schema: CHGame tools/gamecfg.py)."""
from pathlib import Path as _Path

TESTS = {
    "test_save": dict(sources=["tools/tests/test_save.cpp", "Save.cpp", "lib/chgame/Save.cpp"],
                      includes=["lib"], defines=["CHSIM"], args="none",
                      extra_flags=["-I" + str(_Path(__file__).resolve().parent / "tests" / "save_host")]),
    "test_pachi": dict(sources=["tools/tests/test_pachi.cpp", "Pachi.cpp", "tools/tests/card_host.cpp", "src/kit/Fix.cpp"],
                       opt="-O1", args="pass"),
}
QUICK_ARGS = []

CARD = dict(scripts="", file="sdcard/PACHINKO.DAT", build=["tools/build_sd.py"])

def before_tests(ctx):
    result=ctx.run(["tools/build_sd.py"])
    if result.returncode: raise SystemExit(result.stdout+result.stderr)

SIM_TESTS = ["tools/sd_test.py", "tools/solo_test.py"]

# Nothing here calls attachInterrupt(): leave the core's external-interrupt
# module out (about 450 B on both boards).
DEFINES = ["EXTI_MODULE_DISABLED"]
