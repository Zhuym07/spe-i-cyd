"""Keep user directories out of __FILE__ strings."""
Import("env")
from pathlib import Path
for path in {Path.home(), Path(env.subst("$PROJECT_DIR")), Path(env.subst("$PROJECT_CORE_DIR"))}:
    if path.is_absolute():
        for prefix in {str(path),path.as_posix()}:
            env.Append(CCFLAGS=["-fmacro-prefix-map="+prefix+"=build"])

import runpy
# Generate into the per-environment build directory, never the source tree.
generated = Path(env.subst("$PROJECT_DIR")) / ".pio" / "packed" / env.subst("$PIOENV")
runpy.run_path(str(Path(env.subst("$PROJECT_DIR")) / "pack_assets.py"))["build"](generated / "packed_data.h")
env.Append(CPPPATH=[str(generated)])

# Validate the original project credits even in a firmware-only checkout.
# The pre-build check covers navigation; the post-build check covers linked data.
about_checks = runpy.run_path(str(Path(env.subst("$PROJECT_DIR")) / "check_about.py"))
about_checks["check_source"]()

def verify_about(source, target, env):
    about_checks["check_image"](target[0].get_abspath())

env.AddPostAction("$BUILD_DIR/${PROGNAME}.bin", verify_about)
