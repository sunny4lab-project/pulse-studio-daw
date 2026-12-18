"""Pulse Design Bridge, Phase 4: compare native captures with the Figma render at the same size.

usage: py -3 tools/design-bridge/compare.py <figma.png> <out dir> <label>=<native.png> [<label>=<native.png> ...]
       [--region name=x,y,w,h ...]

For every native capture it writes
  <label>-overlay.png    the Figma render and the capture blended 50 / 50
  <label>-heatmap.png    per-pixel difference, black (equal) to red / yellow / white (large)
  <label>-side.png       Figma (left) and native (right)
and a metrics table (metrics.md, metrics.json) for the whole image and for each region:
  mean      mean absolute RGB difference, 0-255
  >32       share of pixels whose largest channel difference exceeds 32
  coarse    mean difference after an 8x box reduction (text and sample-value detail averaged out)
  blocks>24 share of 8x8 blocks whose coarse difference exceeds 24
  edge IoU  overlap of panel and control outlines (edge maps, 4x reduced), intersection over union
Pillow only; deterministic.
"""
import json, os, sys
from PIL import Image, ImageChops, ImageFilter, ImageStat


def load(p, size=None):
    im = Image.open(p).convert("RGB")
    if size and im.size != size:
        raise SystemExit("%s is %dx%d, expected %dx%d (capture at the Figma frame size)" % (p, im.size[0], im.size[1], size[0], size[1]))
    return im


def metrics(a, b):
    d = ImageChops.difference(a, b)
    mean = sum(ImageStat.Stat(d).mean) / 3.0
    r, g, bl = d.split()
    big = ImageChops.lighter(ImageChops.lighter(r, g), bl).point(lambda v: 255 if v > 32 else 0)
    share = ImageStat.Stat(big).mean[0] / 255.0
    w, h = a.size
    ca, cb = a.resize((max(1, w // 8), max(1, h // 8)), Image.BOX), b.resize((max(1, w // 8), max(1, h // 8)), Image.BOX)
    cd = ImageChops.difference(ca, cb)
    coarse = sum(ImageStat.Stat(cd).mean) / 3.0
    cr, cg, cbl = cd.split()
    blocks = ImageStat.Stat(ImageChops.lighter(ImageChops.lighter(cr, cg), cbl).point(lambda v: 255 if v > 24 else 0)).mean[0] / 255.0

    def edges(im):
        e = im.convert("L").filter(ImageFilter.FIND_EDGES).point(lambda v: 255 if v > 24 else 0)
        return e.resize((max(1, w // 4), max(1, h // 4)), Image.BOX).point(lambda v: 255 if v > 0 else 0)
    ea, eb = edges(a), edges(b)
    inter = ImageStat.Stat(ImageChops.darker(ea, eb)).sum[0]
    union = ImageStat.Stat(ImageChops.lighter(ea, eb)).sum[0]
    iou = inter / union if union else 1.0
    return {"mean": round(mean, 2), "over32": round(share * 100, 2), "coarse": round(coarse, 2), "blocks24": round(blocks * 100, 2), "edgeIoU": round(iou * 100, 1)}


def heat(a, b):
    d = ImageChops.difference(a, b)
    r, g, bl = d.split()
    m = ImageChops.lighter(ImageChops.lighter(r, g), bl).point(lambda v: min(255, v * 3))
    red = m
    green = m.point(lambda v: max(0, v * 2 - 255))
    blue = m.point(lambda v: max(0, v * 3 - 510))
    return Image.merge("RGB", (red, green, blue))


def main(argv):
    regions = []
    args = []
    i = 0
    while i < len(argv):
        if argv[i] == "--region":
            name, box = argv[i + 1].split("=")
            regions.append((name, tuple(int(v) for v in box.split(","))))
            i += 2
        else:
            args.append(argv[i])
            i += 1
    figma_path, out = args[0], args[1]
    os.makedirs(out, exist_ok=True)
    figma = load(figma_path)
    rows = []
    for item in args[2:]:
        label, path = item.split("=", 1)
        nat = load(path, figma.size)
        Image.blend(figma, nat, 0.5).save(os.path.join(out, label + "-overlay.png"), optimize=True)
        heat(figma, nat).save(os.path.join(out, label + "-heatmap.png"), optimize=True)
        side = Image.new("RGB", (figma.size[0] * 2 + 16, figma.size[1]), (255, 255, 255))
        side.paste(figma, (0, 0)); side.paste(nat, (figma.size[0] + 16, 0))
        side.save(os.path.join(out, label + "-side.png"), optimize=True)
        entry = {"label": label, "capture": os.path.basename(path), "whole": metrics(figma, nat), "regions": {}}
        for name, (x, y, w, h) in regions:
            box = (x, y, x + w, y + h)
            entry["regions"][name] = metrics(figma.crop(box), nat.crop(box))
        rows.append(entry)
    with open(os.path.join(out, "metrics.json"), "w", encoding="utf-8", newline="\n") as f:
        json.dump({"figma": os.path.basename(figma_path), "size": list(figma.size), "results": rows}, f, indent=1)
        f.write("\n")
    L = ["# Native capture vs Figma render (%dx%d)" % figma.size, "",
         "Figma render: `%s`. Lower is closer for mean, >32, coarse and blocks; higher is closer for edge IoU." % os.path.basename(figma_path), "",
         "| Capture | Area | Mean diff | Pixels >32 | Coarse 1/8 | Blocks >24 | Edge IoU |", "|---|---|---|---|---|---|---|"]
    for r in rows:
        for area, m in [("whole", r["whole"])] + sorted(r["regions"].items()):
            L.append("| %s | %s | %.2f | %.2f%% | %.2f | %.2f%% | %.1f%% |" % (r["label"], area, m["mean"], m["over32"], m["coarse"], m["blocks24"], m["edgeIoU"]))
    with open(os.path.join(out, "metrics.md"), "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(L) + "\n")
    print("\n".join(L))


if __name__ == "__main__":
    main(sys.argv[1:])
