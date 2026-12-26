#!/usr/bin/env python3
"""Keep the repository's Actions caches under GitHub's limit (10 GB for all branches together; round 192d; caches.yml).

  scripts/ci-trim-caches.py [--dry-run] [--limit-mb 7500]
  scripts/ci-trim-caches.py --selftest

Over the limit GitHub drops the caches used least recently, whoever they belong to: on 26 December one push of main and one
work branch drove out main's macOS app cache, and a cold macOS leg takes two hours. A cache can't be updated, every save is
a new one, so the older ones are dead weight. This keeps, in this order:
  1. the newest cache of each kind on main (every branch can read those): always, the macOS ones too;
  2. the newest of each kind on each branch that still exists and each tag, while the total stays under the limit: the macOS ones
     first (five Macs serve every branch, and a cold Mac job takes 80 to 120 minutes), then the most recently used.
A branch's copy of a key that main has too is of no use: the branch reads main's. The limit is far under GitHub's, because a run of
main saves its new caches while the old ones are still there: on 26 December that passed 10 GB, and GitHub dropped main's two
macOS caches (nothing had read them for a while: branches start from their own).
Everything else is deleted. A kind is the key without its commit or run number. A deleted cache only costs compile time.
"""
import json, os, re, subprocess, sys

MAIN = "refs/heads/main"


def kind(key):
    return re.sub(r"-([0-9a-f]{40}|[0-9]{8,}|v[0-9][^-]*(-(alpha|beta|rc)[^-]*)?)$", "", key)


def plan(caches, branches, limit):
    """caches: the API's entries; branches: existing refs. Returns (keep, delete)."""
    newest, delete = {}, []
    of_main = {c["key"] for c in caches if c["ref"] == MAIN}
    for c in sorted(caches, key=lambda c: c["created_at"], reverse=True):
        slot = (c["ref"], kind(c["key"]))
        if slot in newest or c["ref"] not in branches or (c["ref"] != MAIN and c["key"] in of_main):
            delete.append(c)
        else:
            newest[slot] = c
    keep = [c for c in newest.values() if c["ref"] == MAIN]
    total = sum(c["size_in_bytes"] for c in keep)
    for c in sorted((c for c in newest.values() if c["ref"] != MAIN), key=lambda c: ("macos" in c["key"], c["last_accessed_at"]), reverse=True):
        if total + c["size_in_bytes"] <= limit:
            keep.append(c)
            total += c["size_in_bytes"]
        else:
            delete.append(c)
    return keep, delete


def gh(*a):
    return subprocess.run(["gh", "api", *a], check=True, capture_output=True, text=True).stdout


def selftest():
    n = [0]

    def c(ref, key, mb, created, used=None):
        n[0] += 1
        return {"id": n[0], "ref": ref, "key": key, "size_in_bytes": mb << 20, "created_at": created, "last_accessed_at": used or created}
    a, b = "a" * 40, "b" * 40
    caches = [c(MAIN, "core-g++-" + a, 100, "1", "9"), c(MAIN, "core-g++-" + b, 100, "2"), c(MAIN, "core-arm-clang++-" + a, 100, "1"),
              c(MAIN, "obj-51705371844", 100, "3"), c(MAIN, "obj-51705371845", 100, "4"), c(MAIN, "tool-zig0.14.1-juce8.0.4-abc", 10, "0"),
              c("refs/heads/wip/a", "core-mac-" + a, 100, "5"), c("refs/heads/wip/a", "core-mac-" + b, 100, "6"),
              c("refs/heads/wip/b", "core-mac-" + a, 100, "5", "7"), c("refs/heads/gone", "core-mac-" + a, 100, "8"),
              c("refs/pull/5/merge", "core-mac-" + a, 100, "8")]
    keep, delete = plan(caches, {MAIN, "refs/heads/wip/a", "refs/heads/wip/b"}, 450 << 20)
    ok = sorted(x["id"] for x in keep) == [2, 3, 5, 6, 9] and sorted(x["id"] for x in delete) == [1, 4, 7, 8, 10, 11]
    # (main's own caches stay even when they alone are over the limit)
    ok = ok and len(plan(caches, {MAIN}, 0)[0]) == 4 and kind("ccache-macapp-arm64-v0.1.35-beta") == "ccache-macapp-arm64"
    # (a branch's copy of main's key goes; a Mac cache comes before a newer other one)
    c1, c2, c3 = c(MAIN, "surge-macos-1", 100, "1"), c("refs/heads/wip/a", "surge-macos-1", 100, "9"), c("refs/heads/wip/a", "obj-" + a, 100, "9")
    c4 = c("refs/heads/wip/a", "app-macos-15-" + a, 100, "2")
    ok = ok and plan([c1, c2, c3, c4], {MAIN, "refs/heads/wip/a"}, 200 << 20) == ([c1, c4], [c2, c3])
    ok = ok and kind("perflto-v0.1.34-beta-ubuntu-24.04-v1") == kind("perflto-v0.1.34-beta-ubuntu-24.04-v1")
    print("ci-trim-caches selftest: " + ("OK" if ok else "FAILED"))
    return 0 if ok else 1


def main():
    if "--selftest" in sys.argv:
        return selftest()
    limit = int(sys.argv[sys.argv.index("--limit-mb") + 1]) if "--limit-mb" in sys.argv else 7500
    dry, repo = "--dry-run" in sys.argv, os.environ["GITHUB_REPOSITORY"]
    read = lambda path, what: [json.loads(line) for line in gh("--paginate", "repos/%s/%s" % (repo, path), "--jq", what + " | tojson").splitlines()]
    caches = read("actions/caches?per_page=100", ".actions_caches[]")
    branches = {"refs/heads/" + b for b in read("branches?per_page=100", ".[].name")}
    # (a tag's cache serves only a re-run of its release: it stays while there is room)
    branches |= {c["ref"] for c in caches if c["ref"].startswith("refs/tags/")}
    if MAIN not in branches:
        sys.exit("ci-trim-caches: the list of branches has no main: nothing deleted")
    keep, delete = plan(caches, branches, limit << 20)
    failed = 0
    for word, group in (("keep", keep), ("delete", delete)):
        for c in sorted(group, key=lambda c: (c["ref"], c["key"])):
            print("%-6s %6d MB  %-34s %s" % (word, c["size_in_bytes"] >> 20, c["ref"], c["key"]))
            if word == "delete" and not dry:
                failed += subprocess.run(["gh", "api", "-X", "DELETE", "repos/%s/actions/caches/%d" % (repo, c["id"])], capture_output=True).returncode != 0
    size = lambda g: sum(c["size_in_bytes"] for c in g) >> 20
    line = "Caches: %d MB in %d kept, %d MB in %d %s%s" % (size(keep), len(keep), size(delete), len(delete),
                                                          "to delete (dry run)" if dry else "deleted", ", %d could not be deleted" % failed if failed else "")
    print(line)
    with open(os.environ.get("GITHUB_STEP_SUMMARY", os.devnull), "a") as f:
        f.write(line + "\n")
    return 0  # (a cache another run has just replaced is not an error)


if __name__ == "__main__":
    sys.exit(main())
