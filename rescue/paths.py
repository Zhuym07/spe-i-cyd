"""Keep user directories out of __FILE__ strings."""
Import("env")
from pathlib import Path
for path in {Path.home(), Path(env.subst("$PROJECT_DIR")), Path(env.subst("$PROJECT_CORE_DIR"))}:
    if path.is_absolute():
        for prefix in {str(path),path.as_posix()}:
            env.Append(CCFLAGS=["-fmacro-prefix-map="+prefix+"=build"])

# Minimal standalone Chinese labels from the existing reader font.
from struct import unpack_from
root = Path(env.subst("$PROJECT_DIR"))
font = (root.parent / "firmware/reader.bin").read_bytes()
codes = unpack_from("<7544H", font, 8178*2)
chars = sorted({ord(c) for c in ((root / "src/display.h").read_text(encoding="utf8") + (root.parent / "shared/join.h").read_text(encoding="utf8")) if ord(c)>127})
bits = []
for cp in chars:
    offset = (8178+7544)*2 + 32*codes.index(cp)
    bits.append("{" + ",".join(map(str, font[offset:offset+32])) + "}")
output = root / ".pio" / "labels" / env.subst("$PIOENV")
output.mkdir(parents=True, exist_ok=True)
header = output / "update_glyphs.h"
content = ("static const uint16_t cnIds[]={" + ",".join(map(str, chars)) +
           "};\nstatic const uint8_t cnBits[][32]={\n" + ",\n".join(bits) + "};\n").encode()
if not header.exists() or header.read_bytes()!=content:
    header.write_bytes(content)
env.Append(CPPPATH=[str(output)])
