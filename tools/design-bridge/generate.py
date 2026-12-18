"""Pulse Design Bridge, Phase 2: deterministic Figma-to-JUCE code generator.

usage:
  py -3 tools/design-bridge/generate.py           write the generated files
  py -3 tools/design-bridge/generate.py --check   regenerate in memory and fail if any file on disk differs

Inputs (all in the repository, no network, no Figma):
  design/figma/bridge-map.json                  hand-maintained mapping: Figma node ids -> generated names, native components
  design/figma/snapshot/figma-snapshot.json     approved Figma snapshot (frames 3:2, 4:60, 9:7354 and variables)
  design/figma/snapshot/inspector-snapshot.json supplement: Channel Inspector panel 5:3078
  Resources/Fonts/Inter-*-subset.otf            bundled fonts (vertical metrics for the px -> JUCE height factor)

Outputs:
  Source/UI/Generated/FigmaTokens.h        themes (Graphite, Midnight, Silver), geometry variables, typography
  Source/UI/Generated/FigmaStyles.h        fills, gradients, strokes, radii and shadows of the mapped nodes; meter segments
  Source/UI/Generated/FigmaIcons.h         original Figma vectors as juce::Path builders
  Source/UI/Generated/FigmaLayout.h        boxes and derived layout rules (header anchors, rail, strip, master, menu, Inspector)
  Source/UI/Generated/FigmaComponentMap.h  Figma node -> native component and engine binding table
  design/figma/generated/verification-manifest.json   inputs, output hashes, every mapped box and colour for checks
  design/figma/generated/unsupported.md               Figma properties present in the snapshot that the bridge does not draw

The output depends only on the inputs: no timestamps, sorted where order is not given by the design, fixed number format.
"""
import json, os, re, struct, sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
from assemble import js_stringify, fnv1a  # noqa: E402

ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
VERSION = 1
TOKENS = ["background", "toolbar", "surface", "surfaceTop", "border", "text", "muted", "track", "control", "accent",
          "selection", "meterOff", "green", "yellow", "red", "solo"]


class BridgeError(Exception):
    pass


def rel(*p):
    return os.path.join(ROOT, *p)


def read_json(path):
    with open(rel(path), encoding="utf-8") as f:
        return json.load(f)


# ---------------------------------------------------------------- number and colour formatting

def num(v):
    """Fixed C++ float literal: at most 4 decimals, no trailing zeros, never -0."""
    v = round(float(v), 4)
    if v == 0:
        v = 0.0
    s = ("%.4f" % v).rstrip("0").rstrip(".")
    if s in ("-0", ""):
        s = "0"
    if "." not in s:
        s += ".0"
    return s + "f"


def hex_rgb(h):
    h = h.lstrip("#")
    return int(h[0:2], 16), int(h[2:4], 16), int(h[4:6], 16)


def argb(h, alpha=1.0):
    r, g, b = hex_rgb(h)
    a = max(0, min(255, int(round(alpha * 255))))
    return "0x%02x%02x%02x%02xu" % (a, r, g, b)


# ---------------------------------------------------------------- snapshot: verify and resolve templates

def verify_snapshot(doc, path):
    body = dict(doc)
    want = body.pop("fnv1a", None)
    got = fnv1a(js_stringify(body))
    if want != got:
        raise BridgeError("%s: content hash %s does not match the recorded %s" % (path, got, want))
    return want


def flat(n, out=None):
    out = [] if out is None else out
    out.append(n)
    for c in n.get("children", []):
        flat(c, out)
    return out


def expand_instance(inst, template):
    """Rebuild a deduplicated sibling from its template and overrides (see figma-extract.js, diff())."""
    tflat = flat(template)
    if len(tflat) != len(inst["ids"]):
        raise BridgeError("template %s has %d nodes, %s lists %d ids" % (template["id"], len(tflat), inst["id"], len(inst["ids"])))
    tx, ty = template["box"][0], template["box"][1]
    ix, iy = inst["box"][0], inst["box"][1]
    counter = [0]

    def build(t):
        i = counter[0]
        counter[0] += 1
        n = {k: v for k, v in t.items() if k != "children"}
        n["id"] = inst["ids"][i]
        n["box"] = [round(t["box"][0] - tx + ix, 2), round(t["box"][1] - ty + iy, 2), t["box"][2], t["box"][3]]
        for k, v in sorted(inst.get("overrides", {}).get(str(i), {}).items()):
            if v is None:
                n.pop(k, None)
            elif k == "box":
                n["box"] = [round(v[0] + ix, 2), round(v[1] + iy, 2), v[2], v[3]]
            else:
                n[k] = v
        if "children" in t:
            n["children"] = [build(c) for c in t["children"]]
        return n

    out = build(template)
    out["templateOf"] = template["id"]
    return out


def resolve(node):
    if "children" not in node:
        return node
    by_id, kids = {}, []
    for c in node["children"]:
        if "template" in c:
            if c["template"] not in by_id:
                raise BridgeError("template %s of %s is not an earlier sibling" % (c["template"], c["id"]))
            c = expand_instance(c, by_id[c["template"]])
        else:
            c = resolve(c)
        by_id[c["id"]] = c
        kids.append(c)
    node = dict(node)
    node["children"] = kids
    return node


# ---------------------------------------------------------------- colours, tokens, styles

class Design:
    def __init__(self, bridge):
        self.map = bridge
        self.snaps = []
        self.nodes = {}      # id -> node (resolved), boxes in their frame's coordinates
        self.frame_of = {}   # id -> frame id
        self.parent = {}
        for path in bridge["snapshots"]:
            doc = read_json(path)
            h = verify_snapshot(doc, path)
            self.snaps.append((path, h, doc))
            for fr in doc["frames"]:
                r = resolve(fr)
                for n in flat(r):
                    if n["id"] in self.nodes:
                        raise BridgeError("node %s appears twice" % n["id"])
                    self.nodes[n["id"]] = n
                    self.frame_of[n["id"]] = r["id"]
                    for c in n.get("children", []):
                        self.parent[c["id"]] = n["id"]
        main = self.snaps[0][2]
        self.file_key = main["fileKey"]
        cols = {c["name"]: c for c in main["variables"]}
        theme_col = cols[bridge["themes"]["collection"]]
        prefix = bridge["themes"]["prefix"]
        names = [v["name"][len(prefix):] for v in theme_col["vars"] if v["name"].startswith(prefix)]
        if sorted(names) != sorted(TOKENS):
            raise BridgeError("Appearance variables changed: %s (the runtime expects %s)" % (sorted(names), sorted(TOKENS)))
        self.modes = bridge["themes"]["modes"]
        self.theme = {m: {} for m in self.modes}
        for v in theme_col["vars"]:
            t = v["name"][len(prefix):]
            for m in self.modes:
                self.theme[m][t] = v["values"][m]
        geo = cols[bridge["geometryCollection"]]
        mode = geo["modes"][0]["name"]
        self.geometry_mode = mode
        self.geometry = [(v["name"], v["values"][mode]) for v in geo["vars"]]
        self.neutral = bridge["neutralTokens"]
        self.mixes = {}
        # Literal paints of the theme frames (design/figma/snapshot/theme-frames.json): a literal colour of the Main
        # Mixer frame takes each named theme's own value from its Figma frame instead of a token blend.
        tf_path = bridge["themeFrames"]
        self.theme_frames = read_json(tf_path)
        self.theme_frames_hash = fnv1a(js_stringify(self.theme_frames))
        if sorted(self.theme_frames["frames"]) != sorted(self.modes):
            raise BridgeError("theme frames %s do not match the Appearance modes %s" % (sorted(self.theme_frames["frames"]), self.modes))
        self.themed_frame = self.theme_frames["frames"][self.modes[0]]
        self.themed = []           # per-theme literal ARGB triples, in mode order
        self.themed_index = {}
        self.meter_rule = re.compile(r"^Meter \d+ segment \d+$")
        self.unsupported = {}

    def node(self, nid):
        if nid not in self.nodes:
            raise BridgeError("node %s is not in the snapshots" % nid)
        return self.nodes[nid]

    def note(self, what, nid):
        self.unsupported.setdefault(what, [])
        if nid not in self.unsupported[what]:
            self.unsupported[what].append(nid)

    # A neutral literal colour becomes a blend of two Graphite tokens when one is within 2/255 per channel.
    def mix_for(self, h):
        if h in self.mixes:
            return self.mixes[h]
        target = hex_rgb(h)
        mx, mn = max(target), min(target)
        best = None
        if mx > 0 and (mx - mn) / mx <= 0.3:
            g = self.theme[self.modes[0]]
            for a_i, a in enumerate(self.neutral):
                ca = hex_rgb(g[a])
                err = max(abs(ca[k] - target[k]) for k in range(3))
                if err <= 0.5:
                    best = (err, a, None, 0.0)
                    break
            if best is None:
                for a_i, a in enumerate(self.neutral):
                    for b in self.neutral[a_i + 1:]:
                        ca, cb = hex_rgb(g[a]), hex_rgb(g[b])
                        for step in range(1, 200):
                            t = step / 200.0
                            err = max(abs(ca[k] + (cb[k] - ca[k]) * t - target[k]) for k in range(3))
                            if err <= 2.0 and (best is None or err < best[0] - 1e-9):
                                best = (err, a, b, t)
        self.mixes[h] = best
        return best

    def themed_for(self, ctx, h, alpha):
        """Index of the per-theme values of literal colour h on node ctx = (id, 'fills' | 'strokes', gradient), or None
        when the node is not in the theme frames."""
        if ctx is None:
            return None
        nid, kind, gradient = ctx
        if self.frame_of.get(nid) != self.themed_frame:
            return None
        n = self.node(nid)
        ov = self.theme_frames["overrides"].get(nid, {}).get(kind, {})
        vals = []
        for m in self.modes:
            if m in ov:
                v = argb(ov[m], alpha)
            elif m == "Silver" and self.meter_rule.match(n["name"]) and (gradient or kind == "strokes"):
                v = "0x00000000u"
            else:
                v = argb(h, alpha)
            vals.append(v)
        key = tuple(vals)
        if key not in self.themed_index:
            self.themed_index[key] = len(self.themed)
            self.themed.append(key)
        return self.themed_index[key]

    def col(self, paint_or_hex, alpha=1.0, token=None, derive=True, ctx=None):
        """C++ Col initialiser."""
        h = paint_or_hex
        if token:
            return "{%d, -1, 0.f, %s, %s}" % (TOKENS.index(token), argb(h, 1.0), num(alpha))
        t = self.themed_for(ctx, h, alpha)
        if t is not None:
            return self._col(h, alpha, derive)[:-1] + ", %d}" % t
        return self._col(h, alpha, derive)

    def _col(self, h, alpha, derive):
        m = self.mix_for(h) if derive else None
        if m:
            _, a, b, t = m
            if b is None:
                return "{%d, -1, 0.f, %s, %s}" % (TOKENS.index(a), argb(h, 1.0), num(alpha))
            return "{%d, %d, %s, %s, %s}" % (TOKENS.index(a), TOKENS.index(b), num(t), argb(h, 1.0), num(alpha))
        return "{-1, -1, 0.f, %s, 1.0f}" % argb(h, alpha)

    def paint(self, p, nid, box, kind="fills"):
        op = p.get("o", 1.0)
        if p["t"] == "SOLID":
            tok = p.get("v", "")
            tok = tok[len("color/"):] if tok.startswith("color/") else None
            return "{%d, %s, %s}" % (1, self.col(p["c"], 1.0, tok, ctx=(nid, kind, False)), num(op))
        if p["t"] == "GRADIENT_LINEAR":
            (a, b, c), (d, e, f) = p["m"]
            det = a * e - b * d
            if abs(det) < 1e-9:
                raise BridgeError("degenerate gradient on %s" % nid)
            def inv(u, v):
                u2, v2 = u - c, v - f
                return ((e * u2 - b * v2) / det, (-d * u2 + a * v2) / det)
            x0, y0 = inv(0.0, 0.5)
            x1, y1 = inv(1.0, 0.5)
            if len(p["stops"]) > 8:
                self.note("gradient with more than 8 stops (extra stops dropped)", nid)
            stops = []
            for s in p["stops"][:8]:
                tok = s[3][len("color/"):] if len(s) > 3 and s[3].startswith("color/") else None
                stops.append("{%s, %s}" % (num(s[0]), self.col(s[1], s[2], tok, derive=False, ctx=(nid, kind, True))))
            return "{%d, {}, %s, %s, %s, %s, %s, %d, {%s}}" % (2, num(op), num(x0), num(y0), num(x1), num(y1), len(stops), ", ".join(stops))
        self.note("paint type %s (not drawn)" % p["t"], nid)
        return None

    def style(self, nid):
        n = self.node(nid)
        fills = []
        for p in n.get("fills", []) or []:
            q = self.paint(p, nid, n["box"], "fills")
            if q:
                fills.append(q)
        if len(fills) > 2:
            self.note("more than two fills (top two kept)", nid)
            fills = fills[-2:]
        stroke, sw, sa, has = "{}", 0.0, 0, "false"
        strokes = n.get("strokes") or []
        if strokes:
            if n.get("strokeWeight") == "mixed":
                self.note("per-side stroke weights (strokeWeight mixed; stroke not drawn)", nid)
            else:
                q = self.paint(strokes[0], nid, n["box"], "strokes")
                if q:
                    stroke, sw, has = q, n.get("strokeWeight", 1), "true"
                    sa = {"INSIDE": 0, "CENTER": 1, "OUTSIDE": 2}[n.get("strokeAlign", "INSIDE")]
                if len(strokes) > 1:
                    self.note("more than one stroke (first kept)", nid)
        radius = n.get("radius", 0)
        if isinstance(radius, list):
            self.note("per-corner radii (largest used)", nid)
            radius = max(radius)
        fx = []
        for e in n.get("effects", []) or []:
            kind = {"DROP_SHADOW": 1, "INNER_SHADOW": 2}.get(e["t"])
            if kind is None:
                self.note("effect %s (not drawn)" % e["t"], nid)
                continue
            if e.get("spread"):
                self.note("shadow spread", nid)
            off = e.get("off", [0, 0])
            fx.append("{%d, %s, %s, %s, %s, %s}" % (kind, num(e["rad"]), num(off[0]), num(off[1]), num(e.get("spread", 0)), argb(e.get("c", "#000000"), e.get("a", 1))))
        if len(fx) > 3:
            self.note("more than three effects (first three kept)", nid)
            fx = fx[:3]
        ellipse = "true" if n["type"] == "ELLIPSE" else "false"
        while len(fills) < 2:
            fills.append("{}")
        nf = sum(1 for f in fills if f != "{}")
        while len(fx) < 3:
            fx.append("{}")
        ne = sum(1 for f in fx if f != "{}")
        return "{%d, {%s}, %s, %s, %s, %d, %s, %s, %d, {%s}}" % (nf, ", ".join(fills), has, stroke, num(sw), sa, num(radius), ellipse, ne, ", ".join(fx))

    def text(self, nid):
        n = self.node(nid)
        t = n["text"]
        if t.get("letterSpacing", [0])[0]:
            self.note("letter spacing", nid)
        if t.get("lineHeight") != "auto":
            self.note("fixed line height", nid)
        if t.get("case") not in ("ORIGINAL", None):
            self.note("text case transform", nid)
        if t.get("family") != "Inter":
            self.note("font family other than Inter (Inter used)", nid)
        align = {"LEFT": 0, "CENTER": 1, "RIGHT": 2}.get(t.get("alignH"), 0)
        f = (n.get("fills") or [{"t": "SOLID", "c": "#ffffff"}])[0]
        tok = f.get("v", "")
        tok = tok[len("color/"):] if tok.startswith("color/") else None
        return "{%s, %s, %d, %s}" % (num(t["size"]), "true" if "Semi" in t.get("style", "") or "Bold" in t.get("style", "") else "false",
                                     align, self.col(f["c"], f.get("o", 1.0), tok, ctx=(nid, "fills", False)))


# ---------------------------------------------------------------- SVG path data -> juce::Path

TOKEN_RE = re.compile(r"[MLCQZmlcqz]|-?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?")


def path_code(d, ox, oy):
    toks = TOKEN_RE.findall(d)
    out, i, cmd = [], 0, None
    def nums(k):
        nonlocal i
        vals = [float(t) for t in toks[i:i + k]]
        if len(vals) != k:
            raise BridgeError("bad path data: %s" % d[:60])
        i += k
        return vals
    while i < len(toks):
        t = toks[i]
        if t.isalpha():
            cmd = t
            i += 1
            if cmd in "Zz":
                out.append("p.closeSubPath();")
                continue
        if cmd is None or cmd.islower():
            raise BridgeError("relative or missing path command in: %s" % d[:60])
        if cmd == "M":
            x, y = nums(2)
            out.append("p.startNewSubPath(%s, %s);" % (num(x + ox), num(y + oy)))
            cmd = "L"
        elif cmd == "L":
            x, y = nums(2)
            out.append("p.lineTo(%s, %s);" % (num(x + ox), num(y + oy)))
        elif cmd == "C":
            a = nums(6)
            out.append("p.cubicTo(%s, %s, %s, %s, %s, %s);" % tuple(num(v + (ox if k % 2 == 0 else oy)) for k, v in enumerate(a)))
        elif cmd == "Q":
            a = nums(4)
            out.append("p.quadraticTo(%s, %s, %s, %s);" % tuple(num(v + (ox if k % 2 == 0 else oy)) for k, v in enumerate(a)))
        else:
            raise BridgeError("unsupported path command %s" % cmd)
    return out


# ---------------------------------------------------------------- fonts

def font_em_to_height(path):
    with open(rel(path), "rb") as f:
        b = f.read()
    n = struct.unpack(">H", b[4:6])[0]
    tables = {}
    for k in range(n):
        tag, _, off, ln = struct.unpack(">4sIII", b[12 + 16 * k:28 + 16 * k])
        tables[tag.decode("latin-1")] = off
    upm = struct.unpack(">H", b[tables["head"] + 18:tables["head"] + 20])[0]
    asc, desc = struct.unpack(">hh", b[tables["hhea"] + 4:tables["hhea"] + 8])
    return (asc - desc) / upm


# ---------------------------------------------------------------- generation

def header_comment(design, what):
    snaps = ", ".join("%s %s" % (os.path.basename(p), h) for p, h, _ in design.snaps)
    snaps += ", %s %s" % (os.path.basename(design.map["themeFrames"]), design.theme_frames_hash)
    return ("// %s\n// GENERATED by tools/design-bridge/generate.py v%d from Figma file %s (%s; map %s).\n"
            "// Do not edit: change the design or design/figma/bridge-map.json and regenerate. Hand-maintained code lives\n"
            "// outside Source/UI/Generated.\n#pragma once\n") % (what, VERSION, design.file_key, snaps, design.map_hash)


def ident(s):
    return re.sub(r"[^A-Za-z0-9_]", "_", s)


def gen_tokens(D):
    em = font_em_to_height(D.map["fonts"]["regular"])
    em2 = font_em_to_height(D.map["fonts"]["semibold"])
    if abs(em - em2) > 1e-6:
        raise BridgeError("regular and semibold fonts have different vertical metrics")
    L = [header_comment(D, "Design tokens: themes, geometry variables, typography."), '#include "../DesignBridge/BridgeTypes.h"', "",
         "namespace pulse::figma {", "using namespace pulse::bridge;", ""]
    L.append("// Figma 'Pulse Studio / Appearance' modes. Token order: " + ", ".join(TOKENS) + ".")
    for m in D.modes:
        vals = ", ".join(argb(D.theme[m][t]) for t in TOKENS)
        L.append("inline constexpr Theme %s{\"%s\", {%s}};" % (ident(m.lower()), m, vals))
    L.append("inline constexpr const Theme* themes[] = {" + ", ".join("&" + ident(m.lower()) for m in D.modes) + "};")
    L.append("")
    L.append("// Literal colours of the Main Mixer frame per theme (%s), from its Figma theme frames (%s, %s). A Col's"
             % (", ".join(D.modes), os.path.basename(D.map["themeFrames"]), D.theme_frames_hash))
    L.append("// `themed` indexes this table; a user palette uses the Col's token blend instead.")
    L.append("inline constexpr int themedCount = %d;" % max(1, len(D.themed)))
    L.append("inline constexpr Themed themed[themedCount] = {")
    for k, t in enumerate(D.themed or [("0x00000000u",) * len(D.modes)]):
        L.append("  {{%s}},   // %d" % (", ".join(t), k))
    L.append("};")
    L.append("")
    L.append("// Figma 'Pulse Studio / Geometry' variables (mode \"%s\"), design pixels." % D.geometry_mode.replace("\u00d7", "x"))
    L.append("namespace geometry {")
    for name, v in D.geometry:
        L.append("inline constexpr float %s = %s;" % (ident(name), num(v)))
    L.append("} // namespace geometry")
    L.append("")
    L.append("// Inter's ascent + descent is %s em (hhea table of %s): a Figma font size in px is a JUCE font height of px * this."
             % (repr(round(em, 7)), os.path.basename(D.map["fonts"]["regular"])))
    L.append("inline constexpr float emToHeight = %s;" % num(em))
    L.append("")
    L.append("// Text styles (size px, semibold, alignment, colour).")
    L.append("namespace text {")
    for name, nid in D.map["texts"].items():
        L.append("inline constexpr Text %s = %s;   // %s %s" % (ident(name), D.text(nid), nid, D.node(nid)["name"]))
    L.append("} // namespace text")
    L.append("} // namespace pulse::figma")
    return "\n".join(L) + "\n"


def meter_table(D):
    tmpl = D.node(D.map["meter"]["stripTemplate"])
    frame = D.node(D.frame_of[tmpl["id"]])
    strips = [c for c in frame["children"] if c.get("templateOf") == tmpl["id"] or c["id"] == tmpl["id"]]
    off_tok = "color/meterOff"
    per_index = {}
    for s in strips:
        f = flat(s)
        for a, b in D.map["meter"]["columns"]:
            for k, n in enumerate(f[a:b + 1]):
                fills = n.get("fills") or []
                if fills and fills[0].get("v") == off_tok:
                    continue
                sig = json.dumps({"fills": fills}, sort_keys=True)
                per_index.setdefault(k, {}).setdefault(sig, []).append(n["id"])
    count = D.map["meter"]["segmentsPerColumn"]
    table, last = [], None
    observed = []
    for k in range(count):
        if k in per_index:
            sigs = per_index[k]
            if len(sigs) > 1:
                raise BridgeError("meter segment %d is drawn %d different ways: %s" % (k, len(sigs), list(sigs.values())))
            nid = sorted(list(sigs.values())[0])[0]
            last = nid
            observed.append(k)
        if last is None:
            raise BridgeError("lowest meter segment never lit in the design")
        table.append(last)
    return table, observed


def gen_styles(D):
    L = [header_comment(D, "Styles: fills, gradients, strokes, radii and shadows of mapped Figma nodes."), '#include "../DesignBridge/BridgeTypes.h"', "",
         "namespace pulse::figma::style {", "using namespace pulse::bridge;", ""]
    for name, nid in D.map["styles"].items():
        L.append("// %s %s" % (nid, D.node(nid)["name"]))
        L.append("inline constexpr Style %s = %s;" % (ident(name), D.style(nid)))
    table, observed = meter_table(D)
    L.append("")
    L.append("// Lit meter segments, bottom (0) to top (%d), from the lit segments of every strip in frame 4:60. Segments the design"
             % (len(table) - 1))
    L.append("// never shows lit (%s) repeat the highest one it shows." % ", ".join(str(k) for k in range(len(table)) if k not in observed))
    L.append("inline constexpr int meterSegments = %d;" % len(table))
    L.append("inline constexpr Style meterLit[meterSegments] = {")
    for k, nid in enumerate(table):
        L.append("  %s,   // %d: %s" % (D.style(nid), k, nid))
    L.append("};")
    L.append("} // namespace pulse::figma::style")
    return "\n".join(L) + "\n"


def gen_icons(D):
    L = [header_comment(D, "Icons: original Figma vector paths."), '#include "../DesignBridge/BridgeRender.h"', "",
         "namespace pulse::figma::icon {", "using namespace pulse::bridge;", ""]
    for name, nid in D.map["icons"].items():
        fr = D.node(nid)
        fx, fy, fw, fh = fr["box"]
        layers = [n for n in flat(fr) if n["type"] in ("VECTOR", "BOOLEAN_OPERATION", "LINE", "STAR", "POLYGON")]
        if not layers:
            raise BridgeError("icon %s (%s) has no vectors" % (name, nid))
        colours = {}
        for n in layers:
            for p in (n.get("strokes") or []) + (n.get("fills") or []):
                if p["t"] == "SOLID":
                    colours[p["c"]] = colours.get(p["c"], 0) + 1
        ink = sorted(colours.items(), key=lambda kv: (-kv[1], kv[0]))[0][0]
        # Each colour of the icon takes its per-theme values from the layers that use it; they must agree.
        where = {}
        for n in layers:
            for kind in ("strokes", "fills"):
                for p in n.get(kind) or []:
                    if p["t"] == "SOLID":
                        where.setdefault(p["c"], []).append((n["id"], kind, False))
        def icol(c):
            per = {D.themed_for(x, c, 1.0) for x in where.get(c, [])}
            if len(per) > 1:
                raise BridgeError("icon %s: colour %s differs between its layers in the theme frames" % (name, c))
            return D.col(c, ctx=where[c][0] if where.get(c) else None)
        L.append("// %s: Figma %s \"%s\", %s x %s px, %d layer(s). ink %s." % (name, nid, fr["name"], num(fw)[:-1], num(fh)[:-1], len(layers), ink))
        L.append("inline constexpr float %s_w = %s, %s_h = %s;" % (ident(name), num(fw), ident(name), num(fh)))
        L.append("inline constexpr Col %s_ink = %s;" % (ident(name), icol(ink)))
        body = []
        for k, n in enumerate(layers):
            ox, oy = n["box"][0] - fx, n["box"][1] - fy
            fills = [p for p in (n.get("fills") or []) if p["t"] == "SOLID"]
            strokes = [p for p in (n.get("strokes") or []) if p["t"] == "SOLID"]
            if fills:
                geo = n.get("fillGeometry") or n.get("vectorPaths")
                code = []
                for g in geo:
                    code += path_code(g["d"], ox, oy)
                rule = "true" if any(g.get("rule") == "EVENODD" for g in geo) else "false"
                L.append("inline const juce::Path& %s_fill%d() { static const juce::Path path = [] { juce::Path p; p.setUsingNonZeroWinding(%s); %s return p; }(); return path; }"
                         % (ident(name), k, "false" if rule == "true" else "true", " ".join(code)))
                c = fills[0]["c"]
                colour = "ink" if c == ink else "second.isTransparent() ? resolve(Col%s) : second" % icol(c)
                body.append("  fillLayer(g, %s_fill%d(), t, %s);" % (ident(name), k, colour))
            if strokes:
                if n.get("strokeAlign", "CENTER") != "CENTER":
                    D.note("icon stroke not centred (drawn centred)", n["id"])
                code = []
                for g in n["vectorPaths"]:
                    code += path_code(g["d"], ox, oy)
                L.append("inline const juce::Path& %s_stroke%d() { static const juce::Path path = [] { juce::Path p; %s return p; }(); return path; }"
                         % (ident(name), k, " ".join(code)))
                cap = {"ROUND": "juce::PathStrokeType::rounded", "SQUARE": "juce::PathStrokeType::square"}.get(n.get("strokeCap"), "juce::PathStrokeType::butt")
                join = {"ROUND": "juce::PathStrokeType::curved", "BEVEL": "juce::PathStrokeType::beveled"}.get(n.get("strokeJoin"), "juce::PathStrokeType::mitered")
                c = strokes[0]["c"]
                colour = "ink" if c == ink else "second.isTransparent() ? resolve(Col%s) : second" % icol(c)
                body.append("  strokeLayer(g, %s_stroke%d(), t, %s, %s, %s, %s);" % (ident(name), k, num(n["strokeWeight"]), join, cap, colour))
        L.append("// Draws the icon fitted and centred in r. ink: the icon's main colour; second: its other colour (default: the design's).")
        L.append("inline void %s(juce::Graphics& g, juce::Rectangle<float> r, juce::Colour ink, juce::Colour second = {}) {" % ident(name))
        L.append("  const auto t = fitTransform(%s_w, %s_h, r); juce::ignoreUnused(second);" % (ident(name), ident(name)))
        L += body
        L.append("}")
        L.append("")
    L.append("} // namespace pulse::figma::icon")
    return "\n".join(L) + "\n"


def box_of(D, spec):
    n = D.node(spec["id"])
    x, y, w, h = n["box"]
    if "rel" in spec:
        r = D.node(spec["rel"])
        if D.frame_of[r["id"]] != D.frame_of[n["id"]]:
            raise BridgeError("%s and %s are in different frames" % (spec["id"], spec["rel"]))
        x, y = x - r["box"][0], y - r["box"][1]
    return [round(x, 2), round(y, 2), w, h]


def gen_layout(D):
    M = D.map
    L = [header_comment(D, "Layout: boxes and derived layout rules."), '#include "../DesignBridge/BridgeTypes.h"', "",
         "namespace pulse::figma::layout {", "using namespace pulse::bridge;", ""]
    frame = D.node("4:60")
    FW, FH = frame["box"][2], frame["box"][3]
    L.append("// Approved Main Mixer frame 4:60.")
    L.append("inline constexpr float frameWidth = %s, frameHeight = %s;" % (num(FW), num(FH)))
    boxes = {}
    for group, items in M["boxes"].items():
        L.append("")
        L.append("namespace %s {" % ident(group))
        for name, spec in items.items():
            b = box_of(D, spec)
            boxes[(group, name)] = b
            L.append("inline constexpr Box %s{%s, %s, %s, %s};   // %s%s" % (ident(name), num(b[0]), num(b[1]), num(b[2]), num(b[3]), spec["id"],
                                                                               (" rel. " + spec["rel"]) if "rel" in spec else ""))
        L.append("} // namespace %s" % ident(group))

    # Derived rules, each checked against every instance in the design.
    strips = [c for c in frame["children"] if c.get("templateOf") == "4:117" or c["id"] == "4:117"]
    xs = [s["box"][0] for s in strips]
    pitches = sorted(set(round(b - a, 2) for a, b in zip(xs, xs[1:])))
    if len(pitches) != 1:
        raise BridgeError("strip pitch is not uniform: %s" % pitches)
    pitch = pitches[0]
    sw, sh = strips[0]["box"][2], strips[0]["box"][3]
    rail = D.node("4:63")
    master = D.node("4:1005")
    last = strips[-1]
    bank = {
        "stripPitch": pitch, "stripGap": round(pitch - sw, 2), "stripWidth": sw, "stripHeight": sh, "stripCount": len(strips),
        "left": round(strips[0]["box"][0] - (rail["box"][0] + rail["box"][2]), 2),
        "bottom": round(FH - (strips[0]["box"][1] + sh), 2),
        "masterWidth": master["box"][2], "masterExtra": round(master["box"][2] - sw, 2),
        "masterGap": round(master["box"][0] - (last["box"][0] + last["box"][2]), 2),
        "right": round(FW - (master["box"][0] + master["box"][2]), 2),
    }
    if any(s["box"][1] != strips[0]["box"][1] for s in strips) or master["box"][1] != strips[0]["box"][1]:
        raise BridgeError("strips are not top-aligned")
    L.append("")
    L.append("// Channel bank (derived from the %d strips and Master of frame 4:60): strips bottom-aligned %s px above the window"
             % (len(strips), num(bank["bottom"])[:-1]))
    L.append("// bottom, %s px right of the rail, Master pinned %s px from the right edge." % (num(bank["left"])[:-1], num(bank["right"])[:-1]))
    L.append("namespace bank {")
    for k in ["stripPitch", "stripGap", "stripWidth", "stripHeight", "left", "bottom", "masterWidth", "masterExtra", "masterGap", "right"]:
        L.append("inline constexpr float %s = %s;" % (k, num(bank[k])))
    L.append("inline constexpr int stripCount = %d;" % bank["stripCount"])
    L.append("} // namespace bank")

    icons = ["home", "wave", "music", "grid", "sliders", "bars", "folder"]
    ys = [boxes[("rail", k)][1] for k in icons]
    rp = sorted(set(round(b - a, 2) for a, b in zip(ys, ys[1:])))
    if len(rp) != 1:
        raise BridgeError("rail icon pitch not uniform: %s" % rp)
    L.append("")
    L.append("// Navigation rail: seven category icons on a uniform pitch.")
    L.append("namespace railRule {")
    L.append("inline constexpr float iconPitch = %s, firstIconY = %s, iconX = %s, iconSize = %s;" % (num(rp[0]), num(ys[0]), num(boxes[("rail", "home")][0]), num(boxes[("rail", "home")][2])))
    L.append("inline constexpr int iconCount = %d;" % len(icons))
    L.append("} // namespace railRule")

    seg0, seg21 = D.node("4:139"), D.node("4:160")
    trough = D.node("4:138")
    segs = flat(D.node("4:117"))[22:44]
    gaps = sorted(set(round(a["box"][1] - b["box"][1], 2) for a, b in zip(segs, segs[1:])))
    seg_pitch = (seg0["box"][1] - seg21["box"][1]) / 21.0
    if max(gaps) - min(gaps) > 0.02:
        raise BridgeError("meter segment pitch not uniform: %s" % gaps)
    L.append("")
    L.append("// Meter column: %d segments on a %s px pitch inside a %s x %s px trough (segment pitch measured %s..%s)."
             % (len(segs), num(seg_pitch)[:-1], num(trough["box"][2])[:-1], num(trough["box"][3])[:-1], num(min(gaps))[:-1], num(max(gaps))[:-1]))
    L.append("namespace meterRule {")
    L.append("inline constexpr int segments = %d;" % len(segs))
    L.append("inline constexpr float segmentPitch = %s, segmentHeight = %s, segmentInsetX = %s, segmentWidth = %s, bottomInset = %s, columnGap = %s;" % (
        num(seg_pitch), num(seg0["box"][3]), num(seg0["box"][0] - trough["box"][0]), num(seg0["box"][2]),
        num(trough["box"][1] + trough["box"][3] - (seg0["box"][1] + seg0["box"][3])),
        num(D.node("4:161")["box"][0] - (trough["box"][0] + trough["box"][2]))))
    L.append("} // namespace meterRule")

    fader = D.node("4:126")
    ticks = [n for n in flat(fader) if n["name"] == "Tick"]
    L.append("")
    L.append("// Fader track: tick marks (design spacing; the cap position follows the engine's dB scale, the design's sample caps are illustrative).")
    L.append("namespace faderRule {")
    L.append("inline constexpr int ticks = %d;" % len(ticks))
    L.append("inline constexpr float tickY[ticks] = {%s};" % ", ".join(num(t["box"][1] - fader["box"][1]) for t in ticks))
    L.append("inline constexpr float tickX = %s, tickWidth = %s;" % (num(ticks[0]["box"][0] - fader["box"][0]), num(ticks[0]["box"][2])))
    L.append("} // namespace faderRule")

    menu, btn = D.node("4:1075"), D.node("4:82")
    labels = [c for c in menu["children"] if c["name"].startswith("Section / ")]
    lp = sorted(set(round(b["box"][1] - a["box"][1], 2) for a, b in zip(labels, labels[1:])))
    if len(lp) != 1:
        raise BridgeError("Sections rows are not evenly spaced: %s" % lp)
    L.append("")
    L.append("// Sections menu: %d rows, opened %s px right of / %s px below the Sections button's bottom-left corner." % (
        len(labels), num(menu["box"][0] - btn["box"][0])[:-1], num(menu["box"][1] - (btn["box"][1] + btn["box"][3]))[:-1]))
    L.append("namespace menuRule {")
    L.append("inline constexpr float rowPitch = %s, firstRowY = %s, offsetX = %s, offsetY = %s;" % (
        num(lp[0]), num(labels[0]["box"][1] - menu["box"][1]), num(menu["box"][0] - btn["box"][0]), num(menu["box"][1] - (btn["box"][1] + btn["box"][3]))))
    L.append("inline constexpr int rows = %d;" % len(labels))
    L.append("inline constexpr const char* rowLabels[rows] = {%s};" % ", ".join('"%s"' % c["text"]["chars"] for c in labels))
    L.append("} // namespace menuRule")

    hb = M["anchors"]["header"]
    L.append("")
    L.append("// Header anchors: left items keep their x, centre items their offset from the frame centre (x %s), right items" % num(FW / 2)[:-1])
    L.append("// their distance from the right edge. Figma constraints are all MIN; the anchors are set in bridge-map.json.")
    L.append("namespace headerAnchor {")
    for side, names in hb.items():
        for nme in names:
            b = boxes[("header", nme)]
            if side == "left":
                v = b[0]
            elif side == "centre":
                v = b[0] - FW / 2
            else:
                v = FW - b[0]
            L.append("inline constexpr float %s_%s = %s;" % (ident(nme), side, num(v)))
    L.append("} // namespace headerAnchor")

    insp = D.node("5:3078")
    parent = insp["parent"]["box"]
    L.append("")
    L.append("// Channel Inspector panel (frame 5:2359): %s x %s px at x %s, y %s of the 1672 x 941 frame." % (
        num(insp["box"][2])[:-1], num(insp["box"][3])[:-1], num(parent[0])[:-1], num(parent[1])[:-1]))
    L.append("namespace inspectorRule {")
    L.append("inline constexpr float width = %s, top = %s, right = %s, bottom = %s;" % (
        num(insp["box"][2]), num(parent[1] - 54), num(FW - parent[0] - insp["box"][2]), num(FH - parent[1] - insp["box"][3])))
    rows = [D.node("5:3157"), D.node("5:3163"), D.node("5:3169")]
    L.append("inline constexpr float insertPitch = %s;" % num(rows[1]["box"][1] - rows[0]["box"][1]))
    L.append("} // namespace inspectorRule")
    L.append("} // namespace pulse::figma::layout")
    return "\n".join(L) + "\n", boxes, bank


def gen_component_map(D):
    L = [header_comment(D, "Component map: Figma nodes and the native components and engine bindings that implement them."), "",
         "namespace pulse::figma {",
         "struct ComponentMapping { const char* figmaId; const char* figmaName; const char* native; const char* binding; };",
         "inline constexpr ComponentMapping componentMap[] = {"]
    for c in D.map["components"]:
        D.node(c["figma"])
        esc = lambda s: s.replace("\\", "\\\\").replace('"', '\\"')
        L.append('  {"%s", "%s", "%s", "%s"},' % (c["figma"], esc(c["name"]), esc(c["native"]), esc(c["binding"])))
    L.append("};")
    L.append("inline constexpr int componentMapSize = (int)(sizeof(componentMap) / sizeof(componentMap[0]));")
    L.append("} // namespace pulse::figma")
    return "\n".join(L) + "\n"


def scan_unsupported(D):
    for nid, n in sorted(D.nodes.items()):
        if n.get("hidden"):
            D.note("hidden layers (not drawn)", nid)
        if n.get("opacity") not in (None, 1):
            D.note("layer opacity", nid)
        if n.get("rotation"):
            D.note("rotation", nid)
        if n.get("layout"):
            D.note("auto layout (positions taken from the frame)", nid)
        if n.get("arc"):
            D.note("ellipse arcs", nid)
        c = n.get("constraints")
        if c and c != ["MIN", "MIN"] and n["type"] not in ("VECTOR",):
            D.note("constraints other than MIN (anchors from bridge-map.json instead)", nid)
        for p in (n.get("fills") or []) + (n.get("strokes") or []):
            if p["t"] not in ("SOLID", "GRADIENT_LINEAR"):
                D.note("paint type %s" % p["t"], nid)
        for e in n.get("effects") or []:
            if e["t"] not in ("DROP_SHADOW", "INNER_SHADOW"):
                D.note("effect %s" % e["t"], nid)
        if n.get("strokeWeight") == "mixed":
            D.note("per-side stroke weights (strokeWeight mixed; stroke not drawn)", nid)


def gen_unsupported(D):
    L = ["# Figma properties the bridge does not reproduce", "",
         "Generated by `tools/design-bridge/generate.py`. Every property below occurs in the approved snapshot and is either drawn",
         "differently or not drawn. Node ids refer to Figma file `%s`; up to eight examples are listed." % D.file_key, "",
         "| Property | Nodes | Examples |", "|---|---|---|"]
    for what in sorted(D.unsupported):
        ids = D.unsupported[what]
        L.append("| %s | %d | %s |" % (what, len(ids), ", ".join("`%s`" % i for i in ids[:8])))
    L += ["", "Notes:", "",
          "* Figma blur radii are used as JUCE `DropShadow` radii; inner shadows are drawn as a shadow of the shape's outside clipped to the shape.",
          "* Neutral literal colours are matched to a blend of two Graphite tokens (within 2/255 per channel) so they follow the theme;",
          "  gradient stops of machined parts (knob, fader cap, meter segments) keep their literal colours in every theme.",
          "* Midnight and Silver: the Main Mixer literals come from their own frames (theme-frames.json); other pages use the Figma variables and token blends.",
          "* The window minimize / maximize / close glyphs are drawn in the header; the main window reports their areas to the",
          "  operating system (Component::findControlAtPoint), so snapping and resizing stay native.",
          ""]
    return "\n".join(L)


def gen_manifest(D, outputs, boxes, bank):
    m = {"tool": "pulse-design-bridge/generate", "version": VERSION, "figmaFile": D.file_key,
         "approvedVersion": {"note": "The Figma plugin API does not expose a version id; the snapshot content hash identifies the extracted design.",
                             "snapshots": [{"path": p, "fnv1a": h} for p, h, _ in D.snaps]},
         "map": {"path": "design/figma/bridge-map.json", "fnv1a": D.map_hash},
         "outputs": [{"path": p, "fnv1a": fnv1a(t), "bytes": len(t.encode("utf-8"))} for p, t in outputs],
         "bank": bank,
         "boxes": [{"group": g, "name": n, "figma": D.map["boxes"][g][n]["id"], "rel": D.map["boxes"][g][n].get("rel"), "box": b}
                   for (g, n), b in sorted(boxes.items())],
         "regions": [
             {"name": "header", "box": [0, 0, 1672, 54]}, {"name": "rail", "box": [0, 54, 63, 887]},
             {"name": "strips", "box": [81, 410, 1414, 484]}, {"name": "master", "box": [1528, 410, 133, 484]},
             {"name": "sections-menu", "box": [1269, 57, 239, 354]}, {"name": "workspace", "box": [63, 54, 1609, 356]}],
         "components": D.map["components"]}
    return json.dumps(m, indent=1, ensure_ascii=False, sort_keys=False) + "\n"


def generate():
    bridge = read_json("design/figma/bridge-map.json")
    D = Design(bridge)
    D.map_hash = fnv1a(js_stringify(bridge))
    styles, icons = gen_styles(D), gen_icons(D)
    layout, boxes, bank = gen_layout(D)
    files = [   # tokens last: they hold the per-theme literal table the other files index
        ("Source/UI/Generated/FigmaTokens.h", gen_tokens(D)),
        ("Source/UI/Generated/FigmaStyles.h", styles),
        ("Source/UI/Generated/FigmaIcons.h", icons),
    ]
    files.append(("Source/UI/Generated/FigmaLayout.h", layout))
    files.append(("Source/UI/Generated/FigmaComponentMap.h", gen_component_map(D)))
    scan_unsupported(D)
    files.append(("design/figma/generated/unsupported.md", gen_unsupported(D)))
    files.append(("design/figma/generated/verification-manifest.json", gen_manifest(D, list(files), boxes, bank)))
    return files


def main(argv):
    check = "--check" in argv
    try:
        files = generate()
    except BridgeError as e:
        print("design bridge: " + str(e), file=sys.stderr)
        return 2
    stale = []
    for path, text in files:
        full = rel(*path.split("/"))
        old = None
        if os.path.exists(full):
            with open(full, encoding="utf-8", newline="") as f:
                old = f.read().replace("\r\n", "\n")   # a Windows checkout may hold CRLF; the content is what counts
        if old != text:
            stale.append(path)
            if not check:
                os.makedirs(os.path.dirname(full), exist_ok=True)
                with open(full, "w", encoding="utf-8", newline="\n") as f:
                    f.write(text)
        print("%-55s %s %s" % (path, fnv1a(text), "stale" if (check and old != text) else ("written" if old != text else "unchanged")))
    if check and stale:
        print("design bridge: %d generated file(s) differ from the design; run tools/design-bridge/generate.py" % len(stale), file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
