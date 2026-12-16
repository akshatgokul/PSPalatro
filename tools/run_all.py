#!/usr/bin/env python3
"""Build + run the whole host suite: unit suites, gcov coverage, data audit.

Entry points: tests/run_all.ps1 and tests/run_all.sh (both call this).
Exit status is non-zero on any build error, test failure, coverage miss or
unexplained audit difference. Writes the coverage table to
out/coverage.txt when that directory exists.
"""
import concurrent.futures
import glob
import os
import re
import subprocess
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
BUILD = os.path.join(ROOT, "tests", "build")
CFLAGS = ["-Wall", "-Wextra", "-Wno-unused-parameter", "-std=c99", "-O0", "-g", "--coverage", "-I" + os.path.join(ROOT, "src")]
LINE_TARGET = 90.0
GCC = os.environ.get("CC", "gcc")


def run(cmd, **kw):
    return subprocess.run(cmd, capture_output=True, text=True, **kw)


# Engine sources run unchanged on the host against tests/psp_stub headers (pre-existing warnings are the PSP build's gate)
ENGINE = ["game.c", "game_util.c", "automated_events.c", "entity_event.c", "ini.c"]
ENGINE_FLAGS = ["-std=gnu99", "-O0", "-g", "-w", "-I" + os.path.join(ROOT, "tests", "psp_stub"), "-I" + os.path.join(ROOT, "src")]


def includes_engine(src):
    with open(src, encoding="utf-8", errors="replace") as f:
        return re.search(r'#include\s+"(\.\./src/)?global\.h"', f.read()) is not None


def compile_one(src):
    obj = os.path.join(BUILD, os.path.basename(src)[:-2] + ".o")
    if os.path.basename(src) in ENGINE or os.path.basename(src) in ("host_stubs.c", "test_game.c", "test_robust.c"):
        r = run([GCC, *ENGINE_FLAGS, "-c", src, "-o", obj])
        return src, obj, r
    if includes_engine(src):
        # engine-driving tests need the PSP stub headers; unlike the engine sources they keep full warnings
        r = run([GCC, *[f for f in CFLAGS if f not in ("--coverage", "-std=c99")], "-std=gnu99",
                 "-I" + os.path.join(ROOT, "tests", "psp_stub"), "-c", src, "-o", obj])
        return src, obj, r
    # core objects get gcov data; test objects are plain so they are not reported
    flags = CFLAGS if "/core/" in src.replace("\\", "/") else [f for f in CFLAGS if f != "--coverage"]
    r = run([GCC, *flags, "-c", src, "-o", obj])
    return src, obj, r


def build():
    os.makedirs(BUILD, exist_ok=True)
    for stale in glob.glob(os.path.join(BUILD, "*.gcda")):
        os.remove(stale)
    sources = (sorted(glob.glob(os.path.join(ROOT, "src", "core", "*.c"))) + sorted(glob.glob(os.path.join(ROOT, "tests", "test_*.c")))
               + [os.path.join(ROOT, "src", n) for n in ENGINE] + [os.path.join(ROOT, "tests", "host_stubs.c")])
    objs, warnings = [], []
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 4) as pool:
        for src, obj, r in pool.map(compile_one, sources):
            if r.returncode != 0:
                print(r.stderr)
                return None, ["compile failed: " + src]
            if r.stderr.strip():
                warnings.append(r.stderr.strip())
            objs.append(obj)
    exe = os.path.join(BUILD, "tests_run.exe")
    r = run([GCC, "--coverage", "-o", exe, *objs, "-lm"])
    if r.returncode != 0:
        print(r.stderr)
        return None, ["link failed"]
    return exe, warnings


def coverage():
    rows = []
    for src in sorted(glob.glob(os.path.join(ROOT, "src", "core", "*.c"))):
        name = os.path.basename(src)
        r = run(["gcov", "-b", "-o", BUILD, src], cwd=BUILD)
        text = r.stdout
        m = re.search(r"File '[^']*%s'\s*\nLines executed:([\d.]+)%% of (\d+)(?:\s*\nBranches executed:([\d.]+)%% of (\d+))?(?:\s*\nTaken at least once:([\d.]+)%% of (\d+))?" % re.escape(name), text)
        if not m:
            rows.append((name, 0.0, 0, 0.0, 0, 0.0))
            continue
        lines_pct, lines_n = float(m.group(1)), int(m.group(2))
        br_pct = float(m.group(3) or 100)
        br_n = int(m.group(4) or 0)
        taken_pct = float(m.group(5) or 100)
        rows.append((name, lines_pct, lines_n, br_pct, br_n, taken_pct))
    for gcov_file in glob.glob(os.path.join(BUILD, "*.gcov")):
        os.remove(gcov_file)
    return rows


def format_coverage(rows):
    out = ["file                 lines%   lines  branches%  branches  taken%"]
    tot_l = tot_ll = tot_b = tot_bb = tot_t = 0.0
    for name, lp, ln, bp, bn, tp in rows:
        out.append("%-20s %6.2f %7d %10.2f %9d %7.2f" % (name, lp, ln, bp, bn, tp))
        tot_l += lp * ln / 100.0
        tot_ll += ln
        tot_b += bp * bn / 100.0
        tot_bb += bn
        tot_t += tp * bn / 100.0
    out.append("%-20s %6.2f %7d %10.2f %9d %7.2f" % (
        "TOTAL", 100.0 * tot_l / max(tot_ll, 1), int(tot_ll), 100.0 * tot_b / max(tot_bb, 1), int(tot_bb), 100.0 * tot_t / max(tot_bb, 1)))
    return "\n".join(out)


def slots_harness():
    """The real src/save_utility.c against a fake Saved Data Utility (tests/su_slots_test.c). Not part of coverage."""
    exe = os.path.join(BUILD, "su_slots_test.exe")
    core = sorted(glob.glob(os.path.join(ROOT, "src", "core", "*.c")))
    engine = [os.path.join(ROOT, "src", n) for n in ENGINE]
    tests = os.path.join(ROOT, "tests")
    r = run([GCC, "-std=gnu99", "-O0", "-w", "-I" + os.path.join(tests, "psp_stub_su"), "-I" + os.path.join(tests, "psp_stub"),
             "-I" + os.path.join(ROOT, "src"), "-DHOST_REAL_SAVE_UTILITY", "-o", exe, *core, *engine,
             os.path.join(tests, "host_stubs.c"), os.path.join(ROOT, "src", "save_utility.c"),
             os.path.join(tests, "su_slots_test.c"), "-lm"])
    if r.returncode != 0:
        print(r.stderr)
        return False
    r = run([exe], cwd=BUILD)
    sys.stdout.write(r.stdout)
    return r.returncode == 0


def main():
    exe, warnings = build()
    if exe is None:
        print("BUILD FAIL:", warnings[0])
        return 1

    r = run([exe], cwd=BUILD)
    sys.stdout.write(r.stdout)
    if r.stderr:
        sys.stdout.write(r.stderr)
    tests_ok = r.returncode == 0
    slots_ok = slots_harness()
    total = re.search(r"TOTAL suites=(\d+) failed_suites=(\d+) cases=(\d+) assertions=(\d+) failures=(\d+)", r.stdout)

    rows = coverage()
    table = format_coverage(rows)
    team = os.path.join(ROOT, "out")
    if os.path.isdir(team):
        with open(os.path.join(team, "coverage.txt"), "w") as f:
            f.write(table + "\n")
    low = [row[0] for row in rows if row[1] < LINE_TARGET]

    audit = run([sys.executable, "-I", os.path.join(ROOT, "tools", "audit_data.py")])
    audit_lines = audit.stdout.strip().splitlines()

    print()
    print(table)
    print()
    print("AUDIT:", audit_lines[-1] if audit_lines else "(no output)", "" if audit.returncode == 0 else "-> see `python tools/audit_data.py`")
    print()
    print("=" * 64)
    if warnings:
        print("compiler warnings in %d file(s)" % len(warnings))
    if total:
        print("suites %s  cases %s  assertions %s  failures %s" % (total.group(1), total.group(3), total.group(4), total.group(5)))
    print("tests:    %s" % ("PASS" if tests_ok else "FAIL"))
    print("slots:    %s" % ("PASS" if slots_ok else "FAIL"))
    print("coverage: %s" % ("PASS (every core file >= %.0f%% lines)" % LINE_TARGET if not low else "FAIL below %.0f%%: %s" % (LINE_TARGET, ", ".join(low))))
    print("audit:    %s" % ("PASS" if audit.returncode == 0 else "FAIL"))
    ok = tests_ok and slots_ok and not low and audit.returncode == 0 and not warnings
    print("RESULT:   %s" % ("PASS" if ok else "FAIL"))
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
