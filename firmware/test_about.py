"""Exercise the attribution checks using disposable firmware-only copies."""
from pathlib import Path
import tempfile
import unittest
import check_about as about


class AboutTest(unittest.TestCase):
    def setUp(self):
        tmp = tempfile.TemporaryDirectory()
        self.addCleanup(tmp.cleanup)
        self.base = Path(tmp.name)
        (self.base / "src").mkdir()
        for name in ("main.cpp", "about.h", "navigation.h"):
            (self.base / "src" / name).write_bytes((about.root / "src" / name).read_bytes())

    def reject(self, name, old, new):
        path = self.base / "src" / name
        source = path.read_text(encoding="utf-8-sig")
        self.assertIn(old, source)
        path.write_text(source.replace(old, new), encoding="utf-8")
        try:
            with self.assertRaises(SystemExit):
                about.check_source(self.base)
        finally:
            path.write_text(source, encoding="utf-8")

    def test_without_repository_docs(self):
        about.check_source(self.base)

    def test_navigation(self):
        for call in ("Navigation::draw();", "About::draw();", "Navigation::tap(x,y);"):
            self.reject("main.cpp", call, "/* " + call + " */")

        for call in ("enter(ABOUT);", "enter(OPTIONS);", '{Credits,"关于","About"}'):
            self.reject("navigation.h", call, "/* " + call + " */")

    def test_identity(self):
        for value in about.credits.values():
            self.reject("about.h", value, "replacement")

    def test_visibility(self):
        import re
        for field in about.credits:
            source = (self.base / "src/about.h").read_text(encoding="utf-8-sig")
            call = re.search(r"Shelf::text\([^;]*,\s*" + field + r"\b[^;]*;", source)[0]
            self.reject("about.h", call, "// " + call)

    def test_cropped_url(self):
        self.reject("about.h", "project,308", "project,100")

    def test_legal_notices(self):
        for notice in about.notices:
            self.reject("about.h", notice, "missing")

    def test_image(self):
        path = self.base / "test.bin"
        values = [*about.notices, *about.credits.values(), "关于", "小红书", "MakerWorld"]
        blob = "\0".join(values).encode()
        path.write_bytes(blob)
        about.check_image(path)
        for value in values:
            path.write_bytes(blob.replace(value.encode(), b""))
            with self.assertRaises(SystemExit):
                about.check_image(path)


if __name__ == "__main__":
    unittest.main()
