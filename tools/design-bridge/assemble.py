"""Pulse Design Bridge: join the Figma snapshot parts and check them against the hashes Figma reported.

usage: py -3 tools/design-bridge/assemble.py [--check-part N HASH]

The Figma extractor (figma-extract.js) returns the snapshot in four parts when it is run through a
tool that limits the size of a result. Each part is saved unchanged as
design/figma/snapshot/parts/partN.json. This script

  * re-serialises each part exactly as JavaScript's JSON.stringify does and checks its FNV-1a hash
    against the value Figma reported for that part (design/figma/snapshot/parts/hashes.json);
  * joins the parts into design/figma/snapshot/figma-snapshot.json, in the extractor's key order,
    and checks the hash of the whole document against the value Figma reported in part 4.

A mismatch means a part was not copied byte for byte; nothing is written then.
"""
import json, os, sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
SNAP = os.path.join(ROOT, "design", "figma", "snapshot")
PARTS = os.path.join(SNAP, "parts")


def js_stringify(value):
    """JSON text as JavaScript's JSON.stringify writes it (no spaces, non-ASCII kept, ints without .0)."""
    def norm(v):
        if isinstance(v, float) and v.is_integer() and abs(v) < 1e21:
            return int(v)
        if isinstance(v, list):
            return [norm(x) for x in v]
        if isinstance(v, dict):
            return {k: norm(x) for k, x in v.items()}
        return v
    return json.dumps(norm(value), ensure_ascii=False, separators=(",", ":"), allow_nan=False)


def fnv1a(text):
    h = 0x811C9DC5
    for b in text.encode("utf-8"):
        h ^= b
        h = (h * 0x01000193) & 0xFFFFFFFF
    return "%08x" % h


def load(n):
    with open(os.path.join(PARTS, "part%d.json" % n), encoding="utf-8") as f:
        return json.load(f)


def main(argv):
    if len(argv) >= 3 and argv[0] == "--check-part":
        got = fnv1a(js_stringify(load(int(argv[1]))))
        print("part", argv[1], got, "OK" if got == argv[2] else "MISMATCH (Figma: %s)" % argv[2])
        return 0 if got == argv[2] else 1
    with open(os.path.join(PARTS, "hashes.json"), encoding="utf-8") as f:
        expected = json.load(f)
    parts = {}
    ok = True
    for n in (1, 2, 3, 4):
        parts[n] = load(n)
        got = fnv1a(js_stringify(parts[n]))
        good = got == expected[str(n)]
        ok &= good
        print("part %d: %s %s" % (n, got, "OK" if good else "MISMATCH (Figma: %s)" % expected[str(n)]))
    if not ok:
        return 1
    head = parts[1]["head"]
    mixer = dict(parts[2]["frame"])
    mixer["children"] = parts[2]["children"] + parts[3]["children"] + parts[4]["children"]
    snapshot = {
        "tool": head["tool"], "version": head["version"], "fileKey": head["fileKey"], "page": head["page"],
        "frames": [parts[1]["frames"][0], mixer, parts[1]["frames"][1]],
        "variables": head["variables"],
    }
    text = js_stringify(snapshot)
    whole = fnv1a(text)
    if whole != parts[4]["whole"]:
        print("whole snapshot: %s MISMATCH (Figma: %s)" % (whole, parts[4]["whole"]))
        return 1
    snapshot["fnv1a"] = whole
    out = os.path.join(SNAP, "figma-snapshot.json")
    with open(out, "w", encoding="utf-8", newline="\n") as f:
        f.write(js_stringify(snapshot) + "\n")
    print("whole snapshot: %s OK -> %s (%d bytes)" % (whole, os.path.relpath(out, ROOT), len(text.encode("utf-8"))))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
