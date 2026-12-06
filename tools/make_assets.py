"""Regenerate src/app.ico and the Store logos from the same drawing code the app uses.

Needs: a native C compiler (cc) and Pillow (pip install pillow).
Usage: python3 tools/make_assets.py
"""
import os
import subprocess
import tempfile

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def main():
    exe = os.path.join(tempfile.mkdtemp(), "render_lock")
    subprocess.run(["cc", "-O2", os.path.join(ROOT, "tools", "render_lock.c"), "-o", exe, "-lm"],
                   check=True)

    def img(size, small, on=1):
        raw = subprocess.run([exe, str(size), str(on), "0", str(small), "0"],
                             capture_output=True, check=True).stdout
        return Image.frombytes("RGBA", (size, size), raw, "raw", "BGRA")

    sizes = [16, 20, 24, 32, 40, 48, 64, 128, 256]
    icons = [img(s, 1 if s <= 32 else 0) for s in sizes]
    icons[-1].save(os.path.join(ROOT, "src", "app.ico"), format="ICO",
                   sizes=[(s, s) for s in sizes], append_images=icons[:-1])

    assets = os.path.join(ROOT, "store", "Assets")
    img(44, 1).save(os.path.join(assets, "Square44x44Logo.png"))
    img(50, 1).save(os.path.join(assets, "StoreLogo.png"))
    img(150, 0).save(os.path.join(assets, "Square150x150Logo.png"))
    print("assets written")


if __name__ == "__main__":
    main()
