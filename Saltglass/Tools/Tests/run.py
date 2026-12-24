#!/usr/bin/env python3
"""Builds the core with an ordinary C++ compiler and runs every check, several at a time.

    python3 Tools/Tests/run.py                 # everything
    python3 Tools/Tests/run.py sortie touch    # only jobs with these words in their names
    python3 Tools/Tests/run.py --sanitize      # with address and undefined-behaviour checks (slower)

Needs clang++ or g++ (set CXX to choose). Files are built into Tools/Tests/build.
"""
import argparse, concurrent.futures, hashlib, os, pathlib, shutil, subprocess, sys, time

HERE = pathlib.Path(__file__).resolve().parent
CORE = HERE.parent.parent / "Source" / "Saltglass" / "Core"


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    p.add_argument("words", nargs="*")
    p.add_argument("--sanitize", action="store_true")
    p.add_argument("--jobs", type=int, default=os.cpu_count() or 2)
    a = p.parse_args()
    cxx = os.environ.get("CXX") or shutil.which("clang++") or shutil.which("g++")
    if not cxx:
        sys.exit("No C++ compiler found. Install clang or gcc, or set CXX.")
    flags = ["-std=c++17", "-O2", "-Wall", "-Wextra", "-Wshadow", "-fno-exceptions", "-fno-rtti", "-pthread"]
    if a.sanitize:
        flags += ["-g1", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]
    start = time.time()
    headers = b"".join(f.read_bytes() for f in [*sorted(CORE.glob("*.h")), HERE / "Bot.h"])
    out = HERE / "build"
    out.mkdir(exist_ok=True)

    def build(source):
        key = hashlib.sha1(source.read_bytes() + headers + " ".join([cxx, *flags]).encode()).hexdigest()[:16]
        target = out / f"{source.stem}-{key}.o"
        if not target.exists():
            r = subprocess.run([cxx, *flags, "-c", str(source), "-o", str(target)], capture_output=True, text=True)
            if r.returncode or r.stderr:
                print(r.stderr, end="")
            if r.returncode:
                return None
        return str(target)

    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        objects = list(pool.map(build, [*sorted(CORE.glob("*.cpp")), HERE / "Tests.cpp"]))
    if None in objects:
        sys.exit("The build failed.")
    program = out / (("tests-sanitized" if a.sanitize else "tests") + (".exe" if os.name == "nt" else ""))
    subprocess.run([cxx, *flags, *objects, "-o", str(program)], check=True)
    print(f"built in {time.time() - start:.1f} s")

    names = subprocess.run([program, "list"], capture_output=True, text=True, check=True).stdout.split()
    names = [n for n in names if not a.words or any(w in n for w in a.words)]

    def run(name):
        t = time.time()
        try:
            r = subprocess.run([program, name], capture_output=True, text=True, timeout=600)
            return name, r.returncode, r.stdout + r.stderr, time.time() - t
        except subprocess.TimeoutExpired:
            return name, -1, "  took longer than ten minutes\n", time.time() - t

    bad, slowest, start = [], (0.0, ""), time.time()
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as pool:
        for name, code, text, took in pool.map(run, names):
            slowest = max(slowest, (took, name))
            if code:
                bad.append(name)
                print(f"{name}: FAILED\n{text}", end="")
            elif text:
                print(text, end="")
    print(f"{len(names) - len(bad)} of {len(names)} jobs passed in {time.time() - start:.1f} s (slowest: {slowest[1]}, {slowest[0]:.1f} s)")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
