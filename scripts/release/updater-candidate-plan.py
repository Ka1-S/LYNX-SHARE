#!/usr/bin/env python3
"""What updater-candidate.yml has to do (round 192d): checks its inputs, reads the candidate's signed list, says what each older
release must do with the candidate, and writes the matrix.

  updater-candidate-plan.py <folder for SHA256SUMS.txt and .minisig>    env: CANDIDATE, FROM, RUN, ARTIFACT, SUMS_B64, SIG_B64,
                                                                              PUBLIC_LIST, GITHUB_REPOSITORY, GITHUB_OUTPUT
  updater-candidate-plan.py --selftest

The signed files are the bytes that were signed: from the public release, or base64 in the inputs, never through a git checkout
(on Windows that changes the line ends, and 0.1.35 and later then say "bad-signature").
"""
import base64, hashlib, json, os, pathlib, re, subprocess, sys

TAG = re.compile(r"v\d+\.\d+\.\d+(\.\d+)?(-[0-9A-Za-z.]+)?")
SIGNED_SINCE = (0, 1, 35, 0)  # (0.1.34 and older install without looking at a signature)


def number(tag):
    """v0.1.35.1-beta -> (0, 1, 35, 1); v0.1.36-beta -> (0, 1, 36, 0)"""
    parts = [int(n) for n in tag[1:].split("-")[0].split(".")]
    return tuple(parts + [0] * (4 - len(parts)))


def expect(old, candidate, signed):
    if number(old) >= number(candidate):
        return "notoffered"
    return "updated" if signed or number(old) < SIGNED_SINCE else "refused"


def checked(candidate, old, run, artifact, sums, sig, public):
    olds = old.replace(",", " ").split()
    for t in [candidate] + olds:
        if not TAG.fullmatch(t):
            sys.exit("not a release tag: %r" % t)
    if not olds or len(olds) > 8:
        sys.exit("name one to eight older releases")
    if run and not re.fullmatch(r"\d+", run):
        sys.exit("run: the number of a workflow run")
    if bool(run) != bool(artifact) or (artifact and not re.fullmatch(r"[0-9A-Za-z._-]+", artifact)):
        sys.exit("run and artifact belong together (the artifact that holds the setup)")
    if bool(sums) != bool(sig):
        sys.exit("sums_b64 and sig_b64 belong together")
    if public and run:
        sys.exit("public_list is for a candidate that is public: without run and artifact")
    return olds


def selftest():
    c = "v0.1.36-beta"
    ok = number("v0.1.35.1-beta") == (0, 1, 35, 1) and number("v0.1.35-beta") < number("v0.1.35.1-beta") < number(c)
    ok = ok and [expect("v0.1.34-beta", c, s) for s in (True, False)] == ["updated", "updated"]
    ok = ok and [expect("v0.1.35.1-beta", c, s) for s in (True, False)] == ["updated", "refused"]
    ok = ok and expect("v0.1.35.1-beta", "v0.1.35.1-beta", True) == "notoffered" == expect("v0.1.35.1-beta", "v0.1.35-beta", True)
    ok = ok and checked(c, "v0.1.34-beta, v0.1.35.1-beta", "", "", "", "", True) == ["v0.1.34-beta", "v0.1.35.1-beta"]
    for bad in ((c, "v0.1.34;x", "", "", "", "", False), (c, "", "", "", "", "", False), (c, "v0.1.34-beta", "12", "", "", "", False),
                (c, "v0.1.34-beta", "", "", "QQ==", "", False), (c, "v0.1.34-beta", "12", "a", "", "", True), ("main", "v0.1.34-beta", "", "", "", "", False)):
        try:
            checked(*bad)
            ok = False
        except SystemExit:
            pass
    print("updater-candidate-plan selftest: " + ("OK" if ok else "FAILED"))
    return 0 if ok else 1


def main():
    if sys.argv[1:] == ["--selftest"]:
        return selftest()
    out, env = pathlib.Path(sys.argv[1]), lambda k: os.environ.get(k, "").strip()
    out.mkdir(parents=True, exist_ok=True)
    candidate, public = env("CANDIDATE"), env("PUBLIC_LIST") == "true"
    olds = checked(candidate, env("FROM"), env("RUN"), env("ARTIFACT"), env("SUMS_B64"), env("SIG_B64"), public)
    files = {"SHA256SUMS.txt": env("SUMS_B64"), "SHA256SUMS.txt.minisig": env("SIG_B64")}
    signed = True
    if files["SHA256SUMS.txt"]:
        for name, text in files.items():
            (out / name).write_bytes(base64.b64decode("".join(text.split()), validate=True))
    elif not env("RUN"):
        for name in files:
            subprocess.run(["gh", "release", "download", candidate, "-R", os.environ["GITHUB_REPOSITORY"], "-p", name, "-D", str(out)], check=True)
    else:
        signed = False
    sha = {n: hashlib.sha256((out / n).read_bytes()).hexdigest() if signed else "" for n in files}
    setup = "LYNX-%s-setup-x64.exe" % candidate[1:]
    if signed and not re.search(rb"(?m)^[0-9a-f]{64}  " + re.escape(setup).encode() + rb"$", (out / "SHA256SUMS.txt").read_bytes()):
        sys.exit("the signed list has no line for %s (or it has other line ends than the signed one)" % setup)
    matrix = [{"from": t, "expect": expect(t, candidate, signed)} for t in olds]
    with open(os.environ["GITHUB_OUTPUT"], "a") as f:
        f.write("matrix=%s\nsigned=%s\nsums=%s\nsig=%s\n" % (json.dumps({"include": matrix}), str(signed).lower(), sha["SHA256SUMS.txt"], sha["SHA256SUMS.txt.minisig"]))
    print("candidate %s, %s" % (candidate, "signed list %(SHA256SUMS.txt)s, signature %(SHA256SUMS.txt.minisig)s" % sha if signed else "no signed list: 0.1.35 and later must refuse it"))
    for m in matrix:
        print("  %(from)s: %(expect)s" % m)
    return 0


if __name__ == "__main__":
    sys.exit(main())
