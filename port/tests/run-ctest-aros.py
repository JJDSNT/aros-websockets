#!/usr/bin/env python3
"""run-ctest-aros.py PREFIX [--jobs N] [--filter REGEX] [--timeout S]

Runs upstream lws ctest tests on AROS, from the definitions lws' own CMake
registers in the AROS examples build (.work/build-x86_64-ex, configured with
LWS_WITHOUT_TESTAPPS=OFF and LWS_WITH_MINIMAL_EXAMPLES=ON). Tests run in
batches (--batch) per overlay guest (port/run-aros.sh), --jobs guests at once.
A batch that hangs stops at its timeout; the tests it did not reach then run
one per guest, so a hang is pinned on one test and costs only its timeout.

What a test gets in the guest, as ctest gives it on Linux:
  - its WORKING_DIRECTORY, copied to SYS:t/ (without CMakeFiles), as the
    current directory;
  - its arguments, with absolute host paths copied in (SYS:x/N/) and
    rewritten;
  - its ENVIRONMENT, set with SetEnv before the run.
Tests ctest runs through a CMake script, or that need a fixture, are listed
as "skip" with the reason: they need a host-side driver not ported yet.

Writes .work/runs/PREFIX.summary: "<status> <test> <detail>", status pass,
fail (exit code), hang (no exit code by the timeout) or skip.
"""
import argparse, concurrent.futures, json, os, re, shutil, subprocess, sys

here = os.path.dirname(os.path.abspath(__file__))
repo = os.path.dirname(os.path.dirname(here))
work = os.path.join(repo, ".work")
build = os.path.join(work, "build-x86_64-ex")


def quote(a):
    return '"%s"' % a.replace('"', '*"') if re.search(r'[\s";*]', a) or a == "" else a


def test_dir(test, graph):
    """The build directory of the CMakeLists.txt that defines the test: what
    ctest resolves a relative WORKING_DIRECTORY against."""
    node = graph["nodes"][test["backtrace"]]
    while "parent" in node:
        node = graph["nodes"][node["parent"]]
    cml = graph["files"][node["file"]]
    src = os.path.realpath(os.path.join(work, "lws-5.1.0"))
    return os.path.join(build, os.path.relpath(os.path.dirname(os.path.realpath(cml)), src))


def plan(test, graph):
    props = {p["name"]: p["value"] for p in test.get("properties", [])}
    cmd = test.get("command")
    if not cmd:
        return None, "not-built"
    if cmd[0].endswith("cmake"):
        return None, "cmake-script"
    if "FIXTURES_REQUIRED" in props:
        return None, "fixture"
    wd = os.path.normpath(os.path.join(test_dir(test, graph), props.get("WORKING_DIRECTORY", ".")))
    if wd in (repo, work, build) or repo.startswith(wd + "/"):
        return None, "working-directory"      # never stage a whole tree
    files, args, n = [(wd, "t")], [], 0
    for a in cmd[1:]:
        if a.startswith("/") and os.path.exists(a):
            if a == wd or a.startswith(wd + "/"):
                args.append(os.path.relpath(a, wd))
            else:
                n += 1
                files.append((a, "x/%d/%s" % (n, os.path.basename(a))))
                args.append("SYS:x/%d/%s" % (n, os.path.basename(a)))
        else:
            args.append(a)
    env = props.get("ENVIRONMENT", [])
    if isinstance(env, str):
        env = [env]
    return {"bin": cmd[0], "args": args, "files": files, "env": env}, None


def run_batch(prefix, idx, batch, timeout):
    """Boot one guest for several tests. Returns {name: line} for the tests
    that ended (an exit code was written); the others are left out."""
    rn = "%s-b%03d" % (prefix, idx)
    stage = os.path.join(work, "runs", rn + ".stage")
    shutil.rmtree(stage, ignore_errors=True)
    shutil.rmtree(os.path.join(work, "runs", rn), ignore_errors=True)
    guest, bins = [], []
    for i, (test, p) in enumerate(batch):
        for src, dest in p["files"]:
            dest = dest.replace("t", "t/%d" % i, 1) if dest == "t" else \
                "x/%d/%s" % (i, dest[2:])
            dst = os.path.join(stage, dest)
            if os.path.isdir(src):
                shutil.copytree(src, dst, ignore=shutil.ignore_patterns("CMakeFiles"))
            else:
                os.makedirs(os.path.dirname(dst), exist_ok=True)
                shutil.copy2(src, dst)
        args = [a.replace("SYS:x/", "SYS:x/%d/" % i, 1) if a.startswith("SYS:x/") else a
                for a in p["args"]]
        envs = [e.split("=", 1) for e in p["env"] if "=" in e]
        guest += ["CD SYS:t/%d" % i]
        guest += ["SetEnv %s %s" % (k, quote(v)) for k, v in envs]
        # lws logs to stderr: *> sends the error stream to the same file
        guest += ["C:%s %s >SYS:out/%d.log *>SYS:out/%d.err" % (os.path.basename(p["bin"]),
                                              " ".join(quote(a) for a in args), i, i),
                  'Echo "rc $RC" >SYS:out/%d.rc' % i]
        guest += ["UnSetEnv %s" % k for k, v in envs]
        if p["bin"] not in bins:
            bins.append(p["bin"])
    specs = ["%s:%s" % (os.path.join(stage, top), top) for top in os.listdir(stage)]
    subprocess.run([os.path.join(repo, "port", "run-aros.sh"), rn, str(timeout)] + bins +
                   ["--"] + guest, env=dict(os.environ, RUN_FILES=" ".join(specs)),
                   stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    shutil.rmtree(stage, ignore_errors=True)
    out = os.path.join(work, "runs", rn, "upper", "out")
    done = {}
    for i, (test, p) in enumerate(batch):
        rc = os.path.join(out, "%d.rc" % i)
        if os.path.exists(rc):
            code = open(rc).read().split()[1]
            done[test["name"]] = ("pass %s 0" if code == "0" else "fail %s " + code) % test["name"]
            done[test["name"]] += "" if code == "0" else "  [%s/%d.log]" % (rn, i)
    return done


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("prefix")
    ap.add_argument("--jobs", type=int, default=6)
    ap.add_argument("--filter", default="api-test")
    ap.add_argument("--timeout", type=int, default=120, help="per test")
    ap.add_argument("--batch", type=int, default=10, help="tests per boot")
    ap.add_argument("--only", help="file with the test names to run")
    a = ap.parse_args()
    js = subprocess.run(["ctest", "--show-only=json-v1"], cwd=build,
                        capture_output=True, text=True, check=True).stdout
    js = json.loads(js)
    graph = js["backtraceGraph"]
    tests = [t for t in js["tests"] if re.search(a.filter, t["name"])]
    if a.only:
        want = set(open(a.only).read().split())
        tests = [t for t in tests if t["name"] in want]
    lines, todo = [], []
    for t in tests:
        p, why = plan(t, graph)
        if p:
            todo.append((t, p))
        else:
            lines.append("skip %s %s" % (t["name"], why))
    summary = os.path.join(work, "runs", a.prefix + ".summary")
    log = open(summary + ".partial", "w", buffering=1)
    for l in lines:
        log.write(l + "\n")
    subprocess.run([os.path.expanduser("~/aros-sdk/tools/disk-check.sh"), work],
                   stdout=subprocess.DEVNULL, check=True)
    # Batches share one boot; a hang ends its batch at the guest timeout.
    # Tests a batch did not reach run again alone, so a hang is pinned on
    # exactly one test.
    batches = [todo[i:i + a.batch] for i in range(0, len(todo), a.batch)]
    alone = []
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        futs = {ex.submit(run_batch, a.prefix, i, b, a.timeout + 20 * len(b)): b
                for i, b in enumerate(batches)}
        for f in concurrent.futures.as_completed(futs):
            done = f.result()
            lines += done.values()
            for l in done.values():
                log.write(l + "\n")
            alone += [tp for tp in futs[f] if tp[0]["name"] not in done]
    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        futs = {ex.submit(run_batch, a.prefix + "-solo", 500 + i, [tp], a.timeout): tp
                for i, tp in enumerate(alone)}
        for f in concurrent.futures.as_completed(futs):
            name = futs[f][0]["name"]
            lines.append(f.result().get(name, "hang %s -" % name))
            log.write(lines[-1] + "\n")
    lines.sort()
    open(summary, "w").write("\n".join(lines) + "\n")
    count = {}
    for l in lines:
        count[l.split()[0]] = count.get(l.split()[0], 0) + 1
    print(" ".join("%s=%d" % kv for kv in sorted(count.items())))


if __name__ == "__main__":
    sys.exit(main())
