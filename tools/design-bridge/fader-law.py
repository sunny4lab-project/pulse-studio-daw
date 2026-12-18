"""Derive the Main Mixer fader position law from the Figma snapshot (frame 4:60).

Each channel strip instance of template 4:117, and the Master 4:1005, has a fader cap (4:135 / 4:1023) and a readout
("-6.0 dB"). The cap centre gives the share of the fader travel for that readout:
share = 1 - (cap.y + cap.h/2 - fader.y) / fader.h. Prints the (dB, share) knots used by
Source/UI/DesignBridge/FigmaParts.h (faderLaw). Equal shares for different dB values are reported, because a fader
position must rise with its value; FigmaParts.h splits them by under half a pixel.
Usage: py -3 tools/design-bridge/fader-law.py [design/figma/snapshot/figma-snapshot.json]
"""
import json, sys

def flat(n, out):
    out.append(n)
    for c in n.get("children", []):
        flat(c, out)
    return out

def main(path):
    d = json.load(open(path, encoding="utf-8"))
    frame = next(f for f in d["frames"] if f["id"] == "4:60")
    def find(i):
        return next(n for n in flat(frame, []) if n["id"] == i)
    knots = []
    for tpl, cap_id, read_id in (("4:117", "4:135", "4:184"), ("4:1005", "4:1023", "4:1072")):
        t = flat(find(tpl), [])
        idx = {n["id"]: k for k, n in enumerate(t)}
        fader = next(n for n in t if n.get("name") == "Fader" or n["id"] in ("4:126", "4:1014"))
        fy, fh = fader["box"][1] - t[0]["box"][1], fader["box"][3]
        def add(cap_box, text):
            db = float(text.replace("dB", "").strip())
            knots.append((db, 1 - (cap_box[1] + cap_box[3] / 2 - fy) / fh))
        cap = find(cap_id)["box"]
        add([0, cap[1] - t[0]["box"][1], 0, cap[3]], find(read_id)["text"]["chars"])
        if tpl == "4:117":
            for inst in frame["children"]:
                if inst.get("template") != tpl:
                    continue
                ov = inst.get("overrides", {})
                c = ov.get(str(idx[cap_id]), {}).get("box") or [0, cap[1] - t[0]["box"][1], 0, cap[3]]
                r = ov.get(str(idx[read_id]), {})
                text = r.get("text", {}).get("chars") if isinstance(r.get("text"), dict) else None
                add(c, text or find(read_id)["text"]["chars"])
    for db, share in sorted(set(knots)):
        print(f"{db:6.1f} dB  share {share:.5f}")

if __name__ == "__main__":
    main(sys.argv[1] if len(sys.argv) > 1 else "design/figma/snapshot/figma-snapshot.json")
