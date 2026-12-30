#!/usr/bin/env python3
"""Builds the browser preview into one self-contained page.

    python3 -m pip install ziglang
    python3 Tools/WebPreview/build.py           # writes Tools/WebPreview/dist/saltglass.html

The page needs nothing else: the game core is compiled to WebAssembly and embedded with its fonts.
"""
import base64, concurrent.futures, hashlib, pathlib, subprocess, sys, time

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
CORE = ROOT / "Source" / "Saltglass" / "Core"
OUT = HERE / "dist"
OBJ = OUT / "obj"
ZIG = [sys.executable, "-m", "ziglang", "c++", "-target", "wasm32-wasi", "-O2", "-std=c++17", "-fno-exceptions", "-fno-rtti"]
FONTS = [("B612", 400, "B612-Regular"), ("B612", 700, "B612-Bold"), ("B612 Mono", 400, "B612Mono-Regular"), ("Marcellus", 400, "Marcellus-Regular"), ("Alegreya Sans", 500, "AlegreyaSans-Medium")]


def compile_one(source, headers):
    key = hashlib.sha1(source.read_bytes() + headers).hexdigest()[:16]
    target = OBJ / f"{source.stem}-{key}.o"
    if not target.exists():
        for old in OBJ.glob(f"{source.stem}-*.o"):
            old.unlink()
        subprocess.run([*ZIG, "-c", str(source), "-o", str(target)], check=True)
    return str(target)


def main():
    OBJ.mkdir(parents=True, exist_ok=True)
    headers = b"".join(p.read_bytes() for p in sorted(CORE.glob("*.h")))
    sources = sorted(CORE.glob("*.cpp")) + [HERE / "Bridge.cpp"]
    with concurrent.futures.ThreadPoolExecutor(4) as pool:
        objects = list(pool.map(lambda s: compile_one(s, headers), sources))
    wasm = OUT / "saltglass.wasm"
    subprocess.run([*ZIG, "-mexec-model=reactor", "-s", *objects, "-o", str(wasm)], check=True)

    b64 = lambda data: base64.b64encode(data).decode()
    faces = "\n".join(
        f'@font-face {{ font-family: "{family}"; font-weight: {weight}; src: url(data:font/ttf;base64,{b64((ROOT / "Content" / "Fonts" / f"{name}.ttf").read_bytes())}); }}'
        for family, weight, name in FONTS)
    script = f'const WASM = "{b64(wasm.read_bytes())}";\n' + (HERE / "shaders.js").read_text("utf-8") + (HERE / "preview.js").read_text("utf-8")
    page = (HERE / "shell.html").read_text("utf-8").replace("/*FONTS*/", faces).replace("/*BUILD*/", time.strftime("%Y-%m-%d %H:%M UTC", time.gmtime())).replace("/*SCRIPT*/", script)
    target = OUT / "saltglass.html"
    target.write_text(page, "utf-8", newline="\n")
    print(f"{target}  {target.stat().st_size // 1024} KB")


if __name__ == "__main__":
    main()
