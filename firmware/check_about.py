"""Source and image checks for upstream attribution. No network or runtime lock."""
from pathlib import Path
import re
import sys

root = Path(__file__).resolve().parent
credits = {
    "project": "https://github.com/Zhuym07/spf-i-cyd",
    "rednote": "@奶油水煮玉米粒",
    "maker": "@CkarFly",
}

notices = ("(C) 2026 Zhuym07 / CkarFly", "GPL-3.0-only  +  7(b) / 7(c)",
           "代码可依许可再分发，不提供担保", "仓库内查阅 LICENSE 和 TERMS.md")

def require(ok, message):
    if not ok:
        raise SystemExit("About check: " + message)

def code(path):
    # Ignore commented-out UI calls, preserving quoted URLs and labels.
    raw = path.read_text(encoding="utf-8-sig")
    return re.sub(r'("(?:\\.|[^"\\])*")|//[^\n]*|/\*.*?\*/',
                  lambda match: match[1] or " ", raw, flags=re.S)

def check_source(base=root):
    main = code(base / "src/main.cpp")
    ui = code(base / "src/about.h")
    nav = code(base / "src/navigation.h")
    for call in ("Navigation::draw();", "Navigation::tap(x,y);", "About::draw();"):
        require(call in main, "missing navigation: " + call)
    for call in ('{Settings,"设置","Settings"}', 'case Settings:enter(OPTIONS);',
                 'case OPTIONS:return &prefs;', 'prefs(options,"设置","Settings")',
                 '{Credits,"关于","About"}', 'case Credits:enter(ABOUT);'):
        require(call in nav, "restore Settings > About: " + call)
    for notice in notices:
        require(notice in ui, "missing legal notice: " + notice)
    for field,value in credits.items():
        require(f'{field}[] = "{value}"' in ui, "missing original " + field)
        draw = re.search(r'Shelf::text\(\s*(\d+),\s*(\d+),\s*' + field +
                         r'(?:,\s*(\d+))?\s*\);',ui)
        require(draw, "not displayed: " + field)
        x, y, end = map(int, draw.groups("314"))
        width = sum(8 if ord(c)<128 else 16 for c in value)
        require(x+width <= min(320,end) and y+16 <= 240, "clipped: " + field)

def check_image(path):
    data = Path(path).read_bytes()
    for value in [*notices, *credits.values(), "关于", "小红书", "MakerWorld"]:
        require(value.encode("utf-8") in data, "missing in firmware: " + value)

if __name__ == "__main__":
    check_source()
    for path in sys.argv[1:]:
        check_image(path)
    print("Settings > About: OK")
