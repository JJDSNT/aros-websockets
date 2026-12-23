#!/usr/bin/env python3
"""run-ctest-aros.py PREFIX [--jobs N] [--filter REGEX] [--timeout S]

Runs upstream lws ctest tests on AROS, from the definitions lws' own CMake
registers in the AROS examples build (.work/build-x86_64-ex, configured with
LWS_WITHOUT_TESTAPPS=OFF and LWS_WITH_MINIMAL_EXAMPLES=ON). Tests run in
batches (--batch) per overlay guest (port/run-aros.sh), --jobs guests at once.
A test with no exit code after --timeout is recorded as a hang and its guest
is stopped; the tests after it go on in a fresh guest. So a hang is pinned on
one test and costs only its timeout.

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
import argparse, concurrent.futures, json, os, re, shutil, subprocess, sys, time

here = os.path.dirname(os.path.abspath(__file__))
repo = os.path.dirname(os.path.dirname(here))
work = os.path.join(repo, ".work")
build = os.environ.get("LWS_BUILD_DIR") or os.path.join(work, "build-x86_64-ex")


def quote(a):
    return '"%s"' % a.replace('"', '*"') if re.search(r'[\s";*]', a) or a == "" else a


def test_dir(test, graph):
    """The build directory of the CMakeLists.txt that defines the test: what
    ctest resolves a relative WORKING_DIRECTORY against."""
    node = graph["nodes"][test["backtrace"]]
    while "parent" in node:
        node = graph["nodes"][node["parent"]]
    cml = graph["files"][node["file"]]
    cache = open(os.path.join(build, "CMakeCache.txt")).read()
    src = os.path.realpath(re.search(r"^CMAKE_HOME_DIRECTORY:\w+=(.*)$", cache, re.M)[1])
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
        if a.startswith("/") and (os.path.exists(a) or a.startswith(build + "/")):
            if a == wd or a.startswith(wd + "/"):
                args.append(os.path.relpath(a, wd))
            elif not os.path.exists(a):
                # a file for the test to create; AROS would take /home/... for
                # a volume and wait for someone to insert it
                args.append(os.path.basename(a))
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
    out = os.path.join(work, "runs", rn, "upper", "out")
    guest_run = subprocess.Popen(
        [os.path.join(repo, "port", "run-aros.sh"), rn, str((timeout + 5) * len(batch) + 60)] +
        bins + ["--"] + guest, env=dict(os.environ, RUN_FILES=" ".join(specs)),
        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
    ended, since = -1, time.monotonic()
    while guest_run.poll() is None:
        time.sleep(0.5)
        n = sum(os.path.exists(os.path.join(out, "%d.rc" % i)) for i in range(len(batch)))
        if n != ended:
            ended, since = n, time.monotonic()
        # the first test also waits for the boot
        elif time.monotonic() - since > timeout + (30 if n == 0 else 0):
            # stop only the guest: run-aros.sh then unmounts and cleans up
            subprocess.run(["pkill", "-KILL", "-s", str(guest_run.pid), "-x", "AROSBootstrap"])
            try:
                guest_run.wait(20)
            except subprocess.TimeoutExpired:
                subprocess.run(["pkill", "-KILL", "-s", str(guest_run.pid)])
                guest_run.wait()
    # what a stopped run leaves behind: overlayfs makes its work directory 000
    left = os.path.join(work, "runs", rn, "ovl-work", "work")
    if os.path.isdir(left):
        os.chmod(left, 0o700)
    for d in ("ovl-work", "merged"):
        shutil.rmtree(os.path.join(work, "runs", rn, d), ignore_errors=True)
    shutil.rmtree(stage, ignore_errors=True)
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
    batches = [todo[i:i + a.batch] for i in range(0, len(todo), a.batch)]

    def run_all(idx, batch):
        """One batch, in as many guests as its hangs need."""
        got, part = [], 0
        while batch:
            done = run_batch("%s%s" % (a.prefix, "" if not part else "-r%d" % part), idx, batch, a.timeout)
            got += done.values()
            # the guest runs them in order: the first without an exit code hung
            rest = [tp for tp in batch if tp[0]["name"] not in done]
            if rest:
                got.append("hang %s -" % rest[0][0]["name"])
            for l in got[-(len(done) + bool(rest)):]:
                log.write(l + "\n")
            batch, part = rest[1:], part + 1
        return got

    with concurrent.futures.ThreadPoolExecutor(a.jobs) as ex:
        for got in ex.map(run_all, range(len(batches)), batches):
            lines += got
    lines.sort()
    open(summary, "w").write("\n".join(lines) + "\n")
    count = {}
    for l in lines:
        count[l.split()[0]] = count.get(l.split()[0], 0) + 1
    print(" ".join("%s=%d" % kv for kv in sorted(count.items())))


if __name__ == "__main__":
    sys.exit(main())
