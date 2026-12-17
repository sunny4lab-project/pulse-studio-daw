"""Phase 4A.1: side-by-side sheets of the approved design, the current (before) and the corrected (after) native UI.

usage: py -3 tools/ui-compare.py <approved dir> <before dir> <after dir> <out dir>
The before/after folders are written by `Pulse Studio.exe --audit-ui <dir>`; the approved folder holds the Figma
frames (Figma-NN-Name.png) and the Design C strip capture (strip-styles/PulseStudio-Strip-C-Rail-standard.png).
"""
import os, sys
from PIL import Image, ImageDraw, ImageFont

approved, before, after, out = sys.argv[1:5]
os.makedirs(out, exist_ok=True)
H = 560
try:
    font = ImageFont.truetype("segoeui.ttf", 22)
    small = ImageFont.truetype("segoeui.ttf", 16)
except OSError:
    font = small = ImageFont.load_default()

# workspace index -> (file stem, approved frame or None)
PAGES = [
    (2, "Mixer", ["Figma-01-MixingConsole.png", os.path.join("strip-styles", "PulseStudio-Strip-C-Rail-standard.png")]),
    (7, "Arrangement", ["Figma-01-Arrangement.png"]),
    (6, "Broadcast-Control", ["Figma-05-Broadcast.png"]),
    (1, "Live-Performance", ["Figma-02-LivePerformance.png"]),
    (13, "Plugin-Manager", ["Figma-03-PluginManager.png"]),
    (8, "AI-Engineer", ["Figma-04-AIEngineer.png"]),
    (3, "Routing-Matrix", ["Figma-06-Routing.png"]),
    (4, "Audio-Devices", ["Figma-07-AudioDevices.png"]),
    (5, "External-Audio", ["Figma-08-ExternalAudio.png"]),
    (9, "Setlist-Manager", ["Figma-09-Setlist.png"]),
    (10, "Snapshots-&-Scenes", ["Figma-10-Snapshots.png"]),
    (15, "Mastering", ["Figma-11-Mastering.png"]),
    (11, "Settings", ["Figma-12-Settings.png"]),
    (0, "Dashboard", []),
    (14, "Instruments", []),
    (12, "Analytics", []),
]


def fit(im, h):
    return im.resize((max(1, round(im.width * h / im.height)), h), Image.LANCZOS)


def stack(paths, h):
    ims = [Image.open(p).convert("RGB") for p in paths]
    each = (h - 6 * (len(ims) - 1)) // len(ims)
    ims = [fit(i, each) for i in ims]
    w = max(i.width for i in ims)
    sheet = Image.new("RGB", (w, h), (12, 14, 17))
    y = 0
    for i in ims:
        sheet.paste(i, (0, y)); y += i.height + 6
    return sheet


def panel(title, im):
    top = 40
    p = Image.new("RGB", (im.width, im.height + top), (24, 27, 31))
    p.paste(im, (0, top))
    ImageDraw.Draw(p).text((10, 8), title, fill=(196, 245, 138), font=font)
    return p


def sheet(size, index, stem, frames, name):
    shot = f"{size}-{index:02d}-{stem}.png"
    b, a = os.path.join(before, shot), os.path.join(after, shot)
    if not (os.path.exists(b) and os.path.exists(a)):
        return None
    cols = []
    if frames:
        cols.append(panel("1  Approved design", stack([os.path.join(approved, f) for f in frames], H)))
    else:
        blank = Image.new("RGB", (int(H * 1.6), H), (18, 20, 24))
        ImageDraw.Draw(blank).text((20, 20), "No approved Figma frame for this page:\ncompared with design/UI_PARITY.md", fill=(160, 170, 180), font=small)
        cols.append(panel("1  Approved design", blank))
    cols.append(panel("2  Current native (before)", fit(Image.open(b).convert("RGB"), H)))
    cols.append(panel("3  Corrected native (after)", fit(Image.open(a).convert("RGB"), H)))
    w = sum(c.width for c in cols) + 12 * (len(cols) + 1)
    s = Image.new("RGB", (w, cols[0].height + 64), (12, 14, 17))
    ImageDraw.Draw(s).text((12, 14), f"{name.replace('-', ' ')}  |  {size.replace('@', ' at ')} %", fill=(230, 235, 240), font=font)
    x = 12
    for c in cols:
        s.paste(c, (x, 52)); x += c.width + 12
    path = os.path.join(out, f"Compare-{size}-{index:02d}-{stem}.png")
    s.save(path)
    return path


made = []
for size in ["1920x1080@100", "1366x768@100", "864x648@125"]:
    for index, stem, frames in PAGES:
        p = sheet(size, index, stem, frames, stem)
        if p:
            made.append(p)
print(len(made), "comparison sheets")
