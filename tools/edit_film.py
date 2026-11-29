#!/usr/bin/env python3
"""The YouTube demo of R3W1ND, cut from what tools/film.cpp filmed (the app at 1.5x, every frame, its takes, the jam).

  edit_film.py FILMDIR OUT.mp4            the film (+ OUT.srt, the subtitles for YouTube)
  edit_film.py FILMDIR --stills F ...     single frames as JPG, for checking

One minute, 32 bars at 128 BPM, 1920x1080 at 30 fps, in the style of the DRUMFRUIT INSECT film: fixed framings of
the real app (no zooming), hard cuts on the beat with a short RGB/slice glitch, split screens, white flashes on the
drop, big type wiped in and glitched out - plus subtitles that tell the story to someone who never heard of it.
"""
import csv, glob, json, os, subprocess, sys
import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

W, H, FPS, BPM = 1920, 1080, 30, 128.0
FPB = FPS * 60.0 / BPM            # frames a beat
AMBER = (255, 181, 71)
SOFT = (255, 210, 143)
RED = (255, 77, 77)
WHITE = (255, 255, 255)
FONT_BIG = "/usr/share/fonts/truetype/google-fonts/ofl/anton/Anton-Regular.ttf"
FONT_SUB = "/usr/share/fonts/opentype/inter/InterDisplay-SemiBold.otf"
FONT_BOLD = "/usr/share/fonts/opentype/inter/InterDisplay-Bold.otf"
FONT_MONO = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"

FILM = sys.argv[1]
STILLS = len(sys.argv) > 2 and sys.argv[2] == "--stills"
OUT = None if STILLS else sys.argv[2]

EV = json.load(open(os.path.join(FILM, "events.json")))
S = EV["scale"]                   # source pixels per app unit
L = {k: [v * S for v in r] for k, r in EV["layout"].items()}
SW, SH = int(1600 * S), int(900 * S)

def ev(name):
    for e in EV["events"]:
        if e["what"] == name:
            return e["t"]
    return None

# ------------------------------------------------------------------------------------------------ framings
# (x, y, w, h) in source pixels, always 16:9
def r169(cx, cy, w):
    h = w * 9 / 16
    x = min(max(cx - w / 2, 0), SW - w)
    y = min(max(cy - h / 2, 0), SH - h)
    return (x, y, w, h)

lanes, tapec = L["lanes"], L["tapeCard"]
tape_x = lanes[0] + 184 * S
F = {
    "all": (0, 0, SW, SH),
    "tape": r169(tapec[0] + tapec[2] / 2, tapec[1] + tapec[3] / 2 - 20 * S, tapec[2] + 30 * S),
    "now": r169(lanes[0] + lanes[2] - 230 * S, lanes[1] + 250 * S, 560 * S),
    "names": r169(lanes[0] + 260 * S, lanes[1] + 260 * S, 600 * S),
    "names_lo": r169(lanes[0] + 260 * S, lanes[1] + 430 * S, 600 * S),
    "mid": r169(lanes[0] + lanes[2] * 0.62, lanes[1] + 300 * S, 700 * S),
    "header": r169(420 * S, 200 * S, 840 * S),
    "save": r169(L["saveCard"][0] + L["saveCard"][2] / 2 - 60 * S, L["saveCard"][1] + 110 * S, 520 * S),
    "reels": r169(L["reelCard"][0] + L["reelCard"][2] / 2 - 30 * S, L["reelCard"][1] + L["reelCard"][3] / 2, 440 * S),
    "takes": r169(L["takesCard"][0] + L["takesCard"][2] / 2 - 40 * S, L["takesCard"][1] + L["takesCard"][3] / 2, 460 * S),
    "options": r169(L["optionsCard"][0] + L["optionsCard"][2] / 2 - 40 * S, L["optionsCard"][1] + L["optionsCard"][3] / 2 + 10 * S, 460 * S),
    "right": r169(L["saveCard"][0] + 100 * S, 430 * S, 860 * S),
    "rescue_l": r169(L["rescue"][0] + 330 * S, L["rescue"][1] + 150 * S, 700 * S),
    "rescue_r": r169(L["rescue"][0] + L["rescue"][2] - 260 * S, L["rescue"][1] + 150 * S, 700 * S),
}
def pane(cx, cy, w=520):          # a column for a split screen
    return (cx - w * S / 2, cy - 540 * S / 2 * (w / 520), w * S, 540 * S * (w / 520))

# ------------------------------------------------------------------------------------------------ the edit
SHOTS = []
def add(b0, b1, **shot): SHOTS.append((b0, b1, shot))

# bars 0-3: the story. The best jam of the night, close framings on the kicks ...
for i, name in enumerate(["now", "names", "mid", "reels", "now", "header", "mid", "names_lo", "now", "mid"]):
    add(i, i + 1, kind="strobe", rect=F[name])
# ... the power cut: the picture slows, tears and collapses like an old screen switched off ...
add(10, 11, kind="tear", rect=F["mid"])
add(11, 16, kind="dark")
# ... and the music goes on: R3W1ND still has everything (the banner appears at 7 s, "Save it" at 11 s)
add(16, 22, kind="crop", rect=F["rescue_l"], flash=1.0, text="GOOD THING YOU HAVE R3W1ND", sub="everything is still there", top=False)
add(22, 25, kind="crop", rect=F["rescue_r"], text="SAVE IT.", sub="41 minutes, every input")
add(25, 28, kind="crop", rect=F["takes"], text="RESCUED.", sub="nothing lost", tag="TAKE 01")
# bars 7-11: what it is
add(28, 36, kind="title")
add(36, 40, kind="crop", rect=F["tape"], text="EVERY INPUT", sub="of your audio interface", tag="ALWAYS RECORDING")
add(40, 44, kind="crop", rect=F["reels"], text="THE LAST 10-60 MIN", sub="a loop of tape that never runs out", tag="TAPE LENGTH", top=True)
add(44, 46, kind="crop", rect=F["header"], glitch=3)
add(46, 47, kind="crop", rect=F["save"], glitch=3)
add(47, 48, kind="crop", rect=F["now"], glitch=3)
# bars 12-15: the drop - SAVE (the click lands at beat 52)
add(48, 53, kind="crop", rect=F["save"], flash=1.0, text="PRESS SAVE", sub="when it was good", tag="S · SPACE · FOOTSWITCH", top=True)
add(53, 56, kind="crop", rect=F["takes"], text="SAVED.", sub="the last five minutes", tag="TAKE 02")
add(56, 58, kind="split", rects=[F["save"], F["takes"]])
add(58, 60, kind="crop", rect=F["tape"], glitch=2)
add(60, 64, kind="files", take=1)
# bars 16-19: what you get
add(64, 66, kind="files", take=1, text="ONE WAV PER INSTRUMENT", sub="named · lined up · 24 bit", tag="YOUR FOLDER", top=True)
add(66, 68, kind="crop", rect=F["names"])
add(68, 72, kind="files", take=1, silent=True, text="SILENT? LEFT OUT.", sub="only what was played", tag="SKIP SILENT", top=True)
add(72, 74, kind="crop", rect=F["options"])
add(74, 76, kind="split", rects=[F["names_lo"], F["options"]])
add(76, 78, kind="crop", rect=F["mid"], glitch=2)
add(78, 80, kind="crop", rect=F["right"])
# bars 20-23: hands on the gear (LEARN clicked at beat 85, the pedal learned at 89, pressed at 93)
add(80, 86, kind="crop", rect=F["options"], text="LEARN", sub="a pad, a key or a footswitch", tag="MIDI SAVE", top=True)
add(86, 91, kind="pedal", rect=F["options"], at=ev("footswitch-learn"), text="FOOTSWITCH = SAVE", sub="hands stay on the gear", top=True)
add(91, 96, kind="pedal", rect=F["takes"], at=ev("footswitch-save"), text="THE TAKE GROWS", sub="press again, nothing is cut", tag="TAKE 02", top=True)
# bars 24-27: just that part (zoom at 96, drag 99-104, SAVE at 107)
add(96, 99, kind="crop", rect=F["tape"], text="ZOOM IN", sub="mouse wheel, down to seconds", tag="WHEEL", top=True)
add(99, 104, kind="crop", rect=F["tape"], text="DRAG. SAVE EXACTLY THAT.", sub="just the part you want", tag="SELECTION", top=True)
add(104, 108, kind="crop", rect=F["save"])
add(108, 112, kind="crop", rect=F["takes"], text="TAKE 03", sub="exactly that part", tag="TAKES")
# bars 28-29: the recap, a cut on every beat
for j, name in enumerate(["tape", "save", "takes", "reels", "names", "options", "now", "tape"]):
    add(112 + j, 113 + j, kind="crop", rect=F[name], glitch=2, flash=0.5 if j == 0 else 0.0,
        text="NEVER LOSE THE BEST TAKE AGAIN." if j < 7 else None, top=True)
# bars 30-31: the end card
add(120, 128, kind="end")
SHOTS.sort(key=lambda s: s[0])

# Subtitles: what a narrator would say, in plain words (also written to OUT.srt).
SUBS = [
    (0.0, 4.6, "You're playing the best jam of the night ..."),
    (5.2, 7.5, "... and then: power cut."),
    (7.5, 10.3, "Good thing you have R3W1ND."),
    (10.3, 13.1, "Everything is still there. One click, and it's saved."),
    (13.1, 16.9, "R3W1ND records every input of your audio interface."),
    (16.9, 18.75, "All the time. In the background."),
    (18.75, 22.5, "It always keeps the last 10 to 60 minutes."),
    (22.5, 26.25, "And when it was good: press SAVE."),
    (26.25, 30.0, "The last minutes are safe, in their own folder."),
    (30.0, 33.75, "One WAV file per instrument, named and lined up."),
    (33.75, 37.5, "Silent inputs are left out automatically."),
    (37.5, 42.6, "Hands on your gear? Teach it a footswitch."),
    (42.6, 45.0, "Press it again later: the take just keeps growing."),
    (45.0, 48.75, "Want just that one part? Zoom in and drag across the tape."),
    (48.75, 52.5, "SAVE keeps exactly that."),
    (52.5, 56.25, "Never lose the best take again."),
    (56.25, 60.0, "R3W1ND. Free for Windows, Mac and Linux."),
]

# ------------------------------------------------------------------------------------------------ data
meters = list(csv.DictReader(open(os.path.join(FILM, "meters.csv"))))
NF = len(meters)
kick = np.array([float(r["KICK"]) for r in meters])
onset = np.zeros(NF)
for i in range(1, NF):
    if kick[i] > 0.08 and kick[i] > kick[i - 1] * 1.3 + 0.01:
        onset[i] = min(1.0, kick[i] * 2.0)
push = np.zeros(NF)
for i in range(NF):
    for k in range(5):
        if i - k >= 0 and onset[i - k] > 0:
            push[i] = max(push[i], onset[i - k] * (1 - k / 5) ** 1.6)
cursor = {int(r["f"]): (float(r["x"]), float(r["y"]), r["down"] == "1", r["visible"] == "1") for r in csv.DictReader(open(os.path.join(FILM, "cursor.csv")))}

def take_files():
    """the takes the film really saved, oldest first: [(folder, [wav names], txt)]"""
    root = os.path.join(FILM, "takes")   # film.cpp's takes, copied next to the frames
    out = []
    for d in sorted(glob.glob(os.path.join(root, "*", "*Take*"))):
        wavs = sorted(os.path.basename(p) for p in glob.glob(os.path.join(d, "*.wav")))
        txt = open(os.path.join(d, "R3W1ND Take.txt")).read() if os.path.exists(os.path.join(d, "R3W1ND Take.txt")) else ""
        out.append((d, wavs, txt))
    out.sort(key=lambda t: os.path.basename(t[0]).split(" Take ")[-1])   # by take number
    return out
TAKES = take_files()

def font(path, size):
    return ImageFont.truetype(path, size)

# ------------------------------------------------------------------------------------------------ frames
_src = {}
def source(f):
    f = min(max(f, 0), NF - 1)
    if f not in _src:
        if len(_src) > 3:
            _src.clear()
        im = Image.open(os.path.join(FILM, "f%05d.jpg" % f)).convert("RGB")
        _src[f] = draw_cursor(im, f)
    return _src[f]

_arrow = None
def draw_cursor(im, f):
    c = cursor.get(f)
    if not c or not c[3]:
        return im
    x, y, down, _ = c
    im = im.copy()
    d = ImageDraw.Draw(im)
    s = 1.6 * S
    pts = [(0, 0), (0, 17), (4.5, 13), (7.5, 20), (10, 19), (7, 12.5), (12.5, 12.5)]
    poly = [(x + px * s, y + py * s) for px, py in pts]
    sh = [(px + 2 * S, py + 3 * S) for px, py in poly]
    d.polygon(sh, fill=(0, 0, 0))
    d.polygon(poly, fill=(255, 255, 255), outline=(0, 0, 0))
    # a click: an amber ring that grows for a few frames
    for k in range(0, 8):
        pc = cursor.get(f - k)
        pp = cursor.get(f - k - 1)
        if pc and pp and pc[2] and not pp[2]:
            r = (10 + k * 7) * S
            a = 1.0 - k / 8.0
            col = tuple(int(AMBER[i] * a + 0 * (1 - a)) for i in range(3))
            d.ellipse((pc[0] - r, pc[1] - r, pc[0] + r, pc[1] + r), outline=col, width=int(4 * S * a) + 1)
            break
    return im

def crop(src, rect, size=(W, H)):
    x, y, w, h = rect
    im = src.resize(size, Image.LANCZOS, box=(x, y, x + w, y + h))
    if size[0] / w > 1.05:
        im = im.filter(ImageFilter.UnsharpMask(radius=1.4, percent=60, threshold=2))
    return im

def split(src, rects):
    n = len(rects)
    gap = 6
    pw = (W - gap * (n - 1)) // n
    out = Image.new("RGB", (W, H), (0, 0, 0))
    for i, (x, y, w, h) in enumerate(rects):
        want_w = h * pw / H
        r2 = (x + (w - want_w) / 2, y, want_w, h)
        out.paste(crop(src, r2, (pw, H)), (i * (pw + gap), 0))
    d = ImageDraw.Draw(out)
    for i in range(1, n):
        x = i * (pw + gap) - gap // 2 - 1
        d.rectangle((x - 1, 0, x + 1, H), fill=AMBER)
    return out

_vign = _grain = None
def finish(a, f):
    global _vign, _grain
    if _vign is None:
        yy, xx = np.mgrid[-1:1:H * 1j, -1:1:W * 1j]
        _vign = (1 - 0.30 * np.clip((xx ** 2 * 0.6 + yy ** 2) - 0.3, 0, 1))[..., None].astype(np.float32)
        rng = np.random.default_rng(7)
        _grain = [rng.normal(0, 3.5, (H // 2, W // 2)).astype(np.float32) for _ in range(6)]
    g = np.repeat(np.repeat(_grain[f % 6], 2, 0), 2, 1)[..., None]
    return a * _vign + g

def glitch(a, f, strength):
    rng = np.random.default_rng(f * 31 + 5)
    s = int(14 * strength)
    out = a.copy()
    out[..., 0] = np.roll(a[..., 0], s, axis=1)
    out[..., 2] = np.roll(a[..., 2], -s, axis=1)
    for _ in range(int(3 + 5 * strength)):
        y0 = rng.integers(0, H - 20)
        hh = rng.integers(6, 60)
        out[y0:y0 + hh] = np.roll(out[y0:y0 + hh], int(rng.integers(-90, 90) * strength), axis=1)
    return out

def shake(a, amt, f):
    if amt <= 0.05:
        return a
    rng = np.random.default_rng(f)
    dx, dy = int(rng.integers(-1, 2) * amt * 4), int(amt * 5 + rng.integers(-1, 2) * amt * 2)
    return np.roll(np.roll(a, dy, axis=0), dx, axis=1)

def over(base, a):
    al = a[..., 3:4] / 255.0
    return base * (1 - al) + a[..., :3] * al

_text_cache = {}
def text_layer(text, sub, tag, top=False, accent=AMBER):
    key = (text, sub, tag, top)
    if key in _text_cache:
        return _text_cache[key]
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    x0, y0 = (110, 120) if top else (110, 560)
    if text:
        size = 160 if len(text) < 14 else (118 if len(text) < 20 else 96)
        fb = font(FONT_BIG, size)
        tb = d.textbbox((0, 0), text, font=fb)
        band = Image.new("L", (W, H), 0)
        bd = ImageDraw.Draw(band)
        bd.rectangle((0, 0, W, y0 + 300) if top else (0, y0 - 40, W, y0 + 330), fill=150)
        band = band.filter(ImageFilter.GaussianBlur(70))
        lay = Image.composite(Image.new("RGBA", (W, H), (0, 0, 0, 255)), lay, band)
        d = ImageDraw.Draw(lay)
        d.rectangle((x0 - 40, y0 + 18, x0 - 28, y0 + (tb[3] - tb[1]) + 22), fill=accent + (255,))
        d.text((x0, y0 - tb[1] + 10), text, font=fb, fill=WHITE + (255,))
        if sub:
            d.text((x0 + 4, y0 + (tb[3] - tb[1]) + 40), sub.upper(), font=font(FONT_SUB, 38), fill=accent + (255,))
    if tag:
        fm = font(FONT_MONO, 26)
        d.rectangle((60, 54, 72, 90), fill=accent + (255,))
        d.text((88, 56), tag, font=fm, fill=(240, 240, 235, 235))
    _text_cache[key] = lay
    return lay

def wipe(layer, t_in, t_out):
    a = np.asarray(layer).astype(np.float32)
    if t_in < 6:
        k = 1 - (1 - (t_in + 1) / 6.0) ** 3
        a = a.copy()
        a[:, int(W * k):, 3] = 0
        a = np.roll(a, int((1 - k) * -60), axis=1)
    if t_out < 3:
        rng = np.random.default_rng(t_out + 99)
        a = a.copy()
        for _ in range(8):
            y0 = rng.integers(0, H - 30)
            a[y0:y0 + 30] = np.roll(a[y0:y0 + 30], int(rng.integers(-120, 120)), axis=1)
        a[..., 3] *= t_out / 3.0
    return a

_sub_cache = {}
def subtitle(a, t):
    line = None
    for s0, s1, txt in SUBS:
        if s0 <= t < s1:
            line = txt
    if not line:
        return a
    if line not in _sub_cache:
        lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
        d = ImageDraw.Draw(lay)
        fs = font(FONT_SUB, 46)
        tb = d.textbbox((0, 0), line, font=fs)
        tw, th = tb[2] - tb[0], tb[3] - tb[1]
        x, y = (W - tw) // 2, H - 150
        d.rounded_rectangle((x - 28, y - 18, x + tw + 28, y + th + 26), radius=14, fill=(8, 8, 8, 185))
        d.text((x - tb[0], y - tb[1] + 2), line, font=fs, fill=(255, 255, 255, 255))
        _sub_cache[line] = np.asarray(lay).astype(np.float32)
    return over(a, _sub_cache[line])

def full(src):
    return src.resize((W, H), Image.LANCZOS)

def blurred(src, k=0.25):
    small = src.resize((320, 180), Image.BILINEAR).filter(ImageFilter.GaussianBlur(5))
    return np.asarray(small.resize((W, H), Image.BILINEAR)).astype(np.float32) * k

_files_cache = {}
def files_card(take, silent):
    """the take's folder as a file list, in the app's colours"""
    key = (take, silent)
    if key in _files_cache:
        return _files_cache[key]
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    folder, wavs, txt = TAKES[take] if take < len(TAKES) else ("Take", [], "")
    names = list(wavs)
    if silent:
        names = names + ["07 Vocal mic.wav"]
    names.sort()
    x0, y0, w = 560, 250, 1180
    rows = len(names) + 1
    h = 120 + rows * 62
    d.rounded_rectangle((x0 + 8, y0 + 12, x0 + w + 8, y0 + h + 12), radius=18, fill=(0, 0, 0, 140))
    d.rounded_rectangle((x0, y0, x0 + w, y0 + h), radius=18, fill=(22, 24, 27, 250), outline=(60, 64, 70, 255), width=2)
    fh = font(FONT_BOLD, 34)
    fm = font(FONT_MONO, 22)
    # folder icon and the folder's name
    d.rounded_rectangle((x0 + 36, y0 + 40, x0 + 86, y0 + 78), radius=6, outline=AMBER + (255,), width=4)
    d.rectangle((x0 + 36, y0 + 34, x0 + 58, y0 + 44), fill=AMBER + (255,))
    d.text((x0 + 108, y0 + 34), os.path.basename(folder) or "Take 01", font=fh, fill=WHITE + (255,))
    d.text((x0 + 108, y0 + 78), "Documents / R3W1ND Recordings / " + os.path.basename(os.path.dirname(folder)), font=fm, fill=(140, 148, 156, 255))
    y = y0 + 130
    for n in names + ["R3W1ND Take.txt"]:
        is_silent = silent and n.startswith("07 ")
        is_txt = n.endswith(".txt")
        col = (120, 126, 134, 255) if is_silent else ((170, 176, 184, 255) if is_txt else WHITE + (255,))
        # file icon: a small wave for audio
        if not is_txt:
            for k in range(9):
                hh = [6, 14, 22, 12, 26, 16, 9, 18, 7][k]
                d.rectangle((x0 + 44 + k * 5, y + 20 - hh // 2, x0 + 46 + k * 5, y + 20 + hh // 2), fill=(AMBER if not is_silent else (90, 94, 100)) + (255,))
        else:
            d.rectangle((x0 + 50, y + 6, x0 + 78, y + 36), outline=(150, 156, 164, 255), width=3)
        d.text((x0 + 108, y + 2), n, font=font(FONT_SUB, 32), fill=col)
        if is_silent:
            tb = d.textbbox((x0 + 108, y + 2), n, font=font(FONT_SUB, 32))
            d.line((tb[0] - 4, (tb[1] + tb[3]) // 2 + 2, tb[2] + 4, (tb[1] + tb[3]) // 2 + 2), fill=RED + (255,), width=4)
            d.text((tb[2] + 24, y + 8), "silent - left out", font=fm, fill=RED + (255,))
        elif not is_txt:
            d.text((x0 + w - 230, y + 8), "24 bit · 5:00", font=fm, fill=(140, 148, 156, 255))
        y += 62
    _files_cache[key] = np.asarray(lay).astype(np.float32)
    return _files_cache[key]

def pedal_layer(k):
    """a footswitch stamped on screen: pressed, with its MIDI message"""
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    cx, cy = 330, H - 420
    press = 1.0 - k
    d.rounded_rectangle((cx - 150, cy - 60, cx + 150, cy + 100), radius=26, fill=(26, 28, 31, 245), outline=(70, 74, 80, 255), width=3)
    top = cy - 40 + int(14 * press)
    d.rounded_rectangle((cx - 110, top, cx + 110, top + 60), radius=14, fill=(60, 63, 68, 255), outline=(120, 124, 130, 255), width=2)
    d.ellipse((cx + 96, cy + 56, cx + 118, cy + 78), fill=AMBER + (int(255 * (0.4 + 0.6 * press)),))
    fm = font(FONT_MONO, 28)
    d.text((cx - 120, cy + 120), "CC 64 · CH 1", font=fm, fill=AMBER + (255,))
    return np.asarray(lay).astype(np.float32)

def title_card(src, f, t):
    bg = blurred(src, 0.35)
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    fb = font(FONT_BIG, 330)
    tb = d.textbbox((0, 0), "R3W1ND", font=fb)
    d.text(((W - (tb[2] - tb[0])) // 2 - tb[0], 240 - tb[1]), "R3W1ND", font=fb, fill=WHITE + (255,))
    fs = font(FONT_SUB, 44)
    line = "THE RECORDER THAT NEVER MISSES IT"
    tb2 = d.textbbox((0, 0), line, font=fs)
    d.text(((W - tb2[2]) // 2, 690), line, font=fs, fill=AMBER + (255,))
    fm = font(FONT_MONO, 26)
    line2 = "SWTD AUDIO  //  WINDOWS · MAC · LINUX"
    tb3 = d.textbbox((0, 0), line2, font=fm)
    d.text(((W - tb3[2]) // 2, 770), line2, font=fm, fill=(200, 200, 200, 255))
    a = np.asarray(lay).astype(np.float32)
    s = int(max(0, 6 - t) * 9 + push[min(f, NF - 1)] * 10)
    out = over(bg, a)
    if s > 0:
        out[..., 0] = np.roll(out[..., 0], s, axis=1)
        out[..., 2] = np.roll(out[..., 2], -s, axis=1)
    return out

def end_card(src, f, t):
    bg = np.asarray(full(src)).astype(np.float32) * (1.0 - 0.75 * min(1.0, t / 10.0))
    lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(lay)
    fq = font(FONT_SUB, 46)
    q = "Why didn't this exist before?"
    tb = d.textbbox((0, 0), q, font=fq)
    d.text(((W - tb[2]) // 2, 150), q, font=fq, fill=SOFT + (255,))
    fb = font(FONT_BIG, 230)
    tb = d.textbbox((0, 0), "R3W1ND", font=fb)
    d.text(((W - (tb[2] - tb[0])) // 2 - tb[0], 250 - tb[1]), "R3W1ND", font=fb, fill=WHITE + (255,))
    fs = font(FONT_SUB, 46)
    for i, (line, c) in enumerate((("FREE  ·  WINDOWS · MAC · LINUX", AMBER), ("with BR41NROD: audio + MIDI of every show", (235, 235, 235)))):
        tb = d.textbbox((0, 0), line, font=fs)
        d.text(((W - tb[2]) // 2, 560 + i * 72), line, font=fs, fill=c + (255,))
    fm = font(FONT_MONO, 32)
    line = "github.com/swtdr34mz-afk/R3W1ND   ·   link in the description"
    tb = d.textbbox((0, 0), line, font=fm)
    d.text(((W - tb[2]) // 2, 780), line, font=fm, fill=(210, 214, 220, 255))
    a = np.asarray(lay).astype(np.float32)
    a[..., 3] *= min(1.0, t / 6.0)
    return over(bg, a)

def frame(f):
    beat = f / FPB
    shot, b0, b1 = SHOTS[-1][2], SHOTS[-1][0], SHOTS[-1][1]
    for s0, s1, sh in SHOTS:
        if s0 <= beat < s1:
            shot, b0, b1 = sh, s0, s1
    f0, f1 = int(round(b0 * FPB)), int(round(b1 * FPB))
    t_in, t_out = f - f0, f1 - 1 - f
    src = source(f)
    kind = shot["kind"]
    if kind == "title":
        return finish(title_card(src, f, t_in), f)
    if kind == "end":
        return finish(end_card(src, f, t_in), f)
    if kind == "strobe":
        a = np.asarray(crop(src, shot["rect"])).astype(np.float32)
        a *= 1.0 if t_in < 6 else max(0.25, 1.0 - (t_in - 6) / 4.0)
        if t_in < 2:
            a = a + (255 - a) * (0.5 if t_in == 0 else 0.18)
            a = glitch(a, f, 0.8)
        hook = "THE BEST JAM OF THE NIGHT" if beat < 4 else "NOBODY PRESSED RECORD."
        since = f - int(round((0 if beat < 4 else 4) * FPB))
        a = over(a, wipe(text_layer(hook, None, None, top=True), since, 99))
        return finish(shake(a, push[min(f, NF - 1)] * 1.5, f), f)
    if kind == "tear":
        # the power cut: the picture slows down, tears apart and collapses into a line, like an old screen
        n = max(1, f1 - f0)
        u = t_in / n
        held = source(f0 + int((1 - (1 - u) ** 2) * n * 0.35))   # time slows to a stop
        a = np.asarray(crop(held, shot["rect"])).astype(np.float32)
        a = glitch(a, f, 0.6 + 2.4 * u)
        a *= 1.0 - 0.4 * u
        if u > 0.55:
            k = (u - 0.55) / 0.45                       # collapse to a bright line
            hh = max(2, int(H * (1 - k) ** 2))
            small = Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).resize((W, hh))
            out = np.zeros_like(a)
            y0 = (H - hh) // 2
            out[y0:y0 + hh] = np.asarray(small).astype(np.float32) * (1 + 1.5 * k)
            a = np.minimum(out, 255)
        return finish(a, f)
    if kind == "dark":
        # nothing but a little static, the words in the dark
        rng = np.random.default_rng(f)
        a = np.zeros((H, W, 3), np.float32) + rng.normal(0, 5, (H, W, 1)).astype(np.float32)
        if t_in < 3:
            a[H // 2 - 1:H // 2 + 1] = 255 * (1 - t_in / 3)
        if t_in > 8:
            lay = Image.new("RGBA", (W, H), (0, 0, 0, 0))
            d = ImageDraw.Draw(lay)
            fb = font(FONT_BIG, 210)
            tb = d.textbbox((0, 0), "POWER CUT.", font=fb)
            flick = 1.0 if (t_in // 3) % 5 != 2 else 0.45
            d.text(((W - (tb[2] - tb[0])) // 2 - tb[0], (H - (tb[3] - tb[1])) // 2 - tb[1] - 60), "POWER CUT.", font=fb,
                   fill=(235, 235, 235, int(255 * flick)))
            la = np.asarray(lay).astype(np.float32)
            if (t_in // 2) % 7 == 3:
                la = np.roll(la, int(rng.integers(-30, 30)), axis=1)
            a = over(a, la)
        return finish(a, f)
    if kind == "files":
        a = blurred(src, 0.3)
        a = over(a, files_card(shot.get("take", 0), shot.get("silent", False)))
    elif kind == "split":
        a = np.asarray(split(src, shot["rects"])).astype(np.float32)
    elif kind == "pedal":
        a = np.asarray(crop(src, shot["rect"])).astype(np.float32)
    else:
        a = np.asarray(crop(src, shot["rect"])).astype(np.float32)
    if shot.get("dim"):
        a *= 1.0 - shot["dim"]
    a = shake(a, push[min(f, NF - 1)] * shot.get("shake", 0.8), f)
    g = shot.get("glitch", 2)
    if t_in < g:
        a = glitch(a, f, 1.0 - t_in / max(1, g))
    fl = shot.get("flash", 0.0)
    if fl > 0 and t_in < 5:
        a = a + (255 - a) * fl * (1 - t_in / 5.0) ** 2
    if kind == "pedal" and shot.get("at") is not None:
        k = (f / FPS - shot["at"]) / 0.35
        if -0.3 < k < 4.0:
            a = over(a, pedal_layer(min(1.0, max(0.0, k))))
    if shot.get("text") or shot.get("tag"):
        a = over(a, wipe(text_layer(shot.get("text"), shot.get("sub"), shot.get("tag"), shot.get("top", False)), t_in, t_out))
    return finish(a, f)

def hud(a, f):
    p = int(W * f / NF)
    a[H - 6:H - 2, :p] = a[H - 6:H - 2, :p] * 0.3 + np.array(AMBER, np.float32) * 0.7
    return a

def render(f):
    a = frame(f)
    a = subtitle(a, f / FPS)
    if 8 <= f / FPB < 120:
        a = hud(a, f)
    return np.clip(a, 0, 255).astype(np.uint8)

def power_cut(src, dst):
    """The jam as filmed, with the power cut: at beat 10 the tape slows down to a stop (pitch falls), a crackle,
    silence with a little hum; at beat 16 a short rise and the music is back, right where it would be."""
    raw = subprocess.check_output(["ffmpeg", "-loglevel", "error", "-i", src, "-f", "f32le", "-ac", "2", "-ar", "48000", "-"])
    x = np.frombuffer(raw, np.float32).reshape(-1, 2).astype(np.float64)
    sr = 48000
    t_stop, t_back = 10 * FPB / FPS, 16 * FPB / FPS
    i0, i1 = int(t_stop * sr), int(t_back * sr)
    y = x.copy()
    # tape stop: the speed falls from 1 to 0 within 0.6 s
    dur = int(0.6 * sr)
    speed = np.linspace(1.0, 0.0, dur) ** 1.5
    pos = i0 + np.cumsum(speed)
    stop = np.stack([np.interp(pos, np.arange(len(x)), x[:, c]) for c in range(2)], axis=1)
    stop *= np.linspace(1.0, 0.3, dur)[:, None]
    y[i0:i1] = 0.0
    y[i0:i0 + dur] = stop
    rng = np.random.default_rng(3)
    # the cut itself: a thump and a burst of crackle
    k0 = i0 + dur
    thump = np.sin(2 * np.pi * 48 * np.arange(int(0.12 * sr)) / sr) * np.exp(-np.arange(int(0.12 * sr)) / (0.03 * sr)) * 0.6
    y[k0:k0 + len(thump)] += thump[:, None]
    n_cr = int(0.35 * sr)
    crackle = rng.normal(0, 1, (n_cr, 2)) * (rng.random((n_cr, 1)) < 0.02) * 0.5 * np.linspace(1, 0, n_cr)[:, None]
    y[k0:k0 + n_cr] += crackle
    # the dark: mains hum and static, very quiet, fading
    n_d = i1 - (k0 + n_cr)
    tt = np.arange(n_d) / sr
    hum = (np.sin(2 * np.pi * 50 * tt) * 0.012 + np.sin(2 * np.pi * 150 * tt) * 0.004) * np.exp(-tt / 1.2)
    y[k0 + n_cr:i1] += hum[:, None] + rng.normal(0, 0.003, (n_d, 2))
    # the way back: a short rising noise sweep into the downbeat
    n_r = int(0.45 * sr)
    rise = rng.normal(0, 1, (n_r, 2))
    for c in range(2):
        lp = 0.0
        out = np.zeros(n_r)
        for j in range(n_r):
            a = 0.02 + 0.5 * (j / n_r) ** 2
            lp += a * (rise[j, c] - lp)
            out[j] = lp
        rise[:, c] = out
    y[i1 - n_r:i1] += rise * (np.linspace(0, 1, n_r) ** 2)[:, None] * 0.35
    y = np.clip(y, -1, 1).astype(np.float32)
    subprocess.run(["ffmpeg", "-y", "-loglevel", "error", "-f", "f32le", "-ar", "48000", "-ac", "2", "-i", "-", dst], input=y.tobytes(), check=True)

def srt(path):
    def ts(t):
        ms = int(round(t * 1000))
        return "%02d:%02d:%02d,%03d" % (ms // 3600000, ms // 60000 % 60, ms // 1000 % 60, ms % 1000)
    with open(path, "w") as fh:
        for i, (s0, s1, txt) in enumerate(SUBS):
            fh.write("%d\n%s --> %s\n%s\n\n" % (i + 1, ts(s0), ts(s1 - 0.05), txt))

if STILLS:
    for f in [int(x) for x in sys.argv[3:]]:
        Image.fromarray(render(f)).save(os.path.join(FILM, "still_%05d.jpg" % f), quality=90)
        print("still", f)
    sys.exit(0)

work = os.path.join(FILM, "sections")
os.makedirs(work, exist_ok=True)
nsec = 16
bounds = [int(round(b * 8 * FPB)) for b in range(nsec + 1)]
bounds[-1] = NF
only = set()
files = []
for i in range(nsec):
    path = os.path.join(work, "s%02d.mp4" % i)
    files.append(path)
    if os.path.exists(path):
        continue
    tmp = path + ".part.mp4"
    p = subprocess.Popen(["ffmpeg", "-y", "-loglevel", "error", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (W, H),
                          "-r", str(FPS), "-i", "-", "-c:v", "libx264", "-crf", "17", "-preset", "veryfast",
                          "-pix_fmt", "yuv420p", tmp], stdin=subprocess.PIPE)
    for f in range(bounds[i], bounds[i + 1]):
        p.stdin.write(render(f).tobytes())
    p.stdin.close()
    if p.wait() != 0:
        raise SystemExit("ffmpeg failed in section %d" % i)
    os.replace(tmp, path)
    print("section", i, "done", flush=True)
with open(os.path.join(work, "list.txt"), "w") as fh:
    for p in files:
        fh.write("file '%s'\n" % os.path.abspath(p))
video = os.path.join(work, "video.mp4")
subprocess.check_call(["ffmpeg", "-y", "-loglevel", "error", "-f", "concat", "-safe", "0", "-i", os.path.join(work, "list.txt"), "-c", "copy", video])
audio = os.path.join(work, "audio_cut.wav")
power_cut(os.path.join(FILM, "audio.wav"), audio)
subprocess.check_call(["ffmpeg", "-y", "-loglevel", "error", "-i", video, "-i", audio, "-map", "0:v", "-map", "1:a",
                       "-c:v", "copy", "-af", "loudnorm=I=-14:TP=-1.0:LRA=9", "-ar", "48000", "-c:a", "aac", "-b:a", "320k", "-shortest", OUT])
srt(os.path.splitext(OUT)[0] + ".srt")
print("done:", OUT)
