"""Keep user directories out of __FILE__ strings."""
Import("env")
from pathlib import Path
for path in {Path.home(), Path(env.subst("$PROJECT_DIR")), Path(env.subst("$PROJECT_CORE_DIR"))}:
    if path.is_absolute():
        for prefix in {str(path),path.as_posix()}:
            env.Append(CCFLAGS=["-fmacro-prefix-map="+prefix+"=build"])
