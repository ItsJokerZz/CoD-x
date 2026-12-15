import os
import re
import sys
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..")
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "docs")
README = os.path.join(ROOT, "README.md")
S = 2
W, H = 960, 715
F = "C:/Windows/Fonts/"

def font(name, size):
    return ImageFont.truetype(F + name, size * S)

f_title = font("segoeui.ttf", 22)
f_head = font("segoeui.ttf", 11)
f_name = font("segoeui.ttf", 15)
f_client = font("segoeui.ttf", 11)
f_tag = font("segoeuib.ttf", 11)
f_pill = font("segoeuib.ttf", 10)

STAGES = ["Planned", "Next up", "In progress", "Nearly done", "Released"]
COLORS = {1: (230, 72, 77), 2: (247, 112, 23), 3: (246, 166, 35), 4: (245, 211, 30), 5: (46, 160, 67)}
PILL_TEXT = {1: (255, 255, 255), 2: (30, 30, 30), 3: (30, 30, 30), 4: (30, 30, 30), 5: (255, 255, 255)}

TABLE = os.path.join(ROOT, "docs", "games.md")

def load_games():
    games = []
    for line in open(TABLE, encoding="utf-8"):
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(cells) < 3 or cells[2] not in STAGES:
            continue
        game = re.sub(r"\[([^\]]*)\]\([^)]*\)", r"\1", cells[0]).replace("**", "").strip()
        m = re.match(r"^(.*?)\s*\((\w+)\)$", game)
        if not m:
            sys.exit(f"bad game cell: {cells[0]}")
        games.append((m.group(2), m.group(1), cells[1], STAGES.index(cells[2]) + 1))
    if not games:
        sys.exit("no games found in " + TABLE)
    return games

GAMES = load_games()

THEMES = {
    "status.gif": dict(bg=(250, 250, 250), empty=(236, 236, 236), ink=(30, 30, 30), muted=(110, 110, 110), line=(228, 228, 228), tag=(40, 40, 40)),
    "status-dark.gif": dict(bg=(13, 17, 23), empty=(33, 38, 45), ink=(230, 237, 243), muted=(139, 148, 158), line=(40, 46, 54), tag=(48, 54, 61)),
}

X0, BAR_X, CELL_W, GAP, BAR_H = 45, 476, 86, 4, 18
ROW_Y0, ROW_H = 107, 58.5
PILL_R = 460

ROW_DELAY = 3
FRAME_MS = 50

def ease(t):
    t = max(0.0, min(1.0, t))
    return 1 - (1 - t) ** 3

def row_frames(level):
    return 8 + 4 * level

def row_state(r, level, f):
    t = (f - r * ROW_DELAY) / row_frames(level)
    return level * ease(t), t >= 1

NAME_MAX = PILL_R - 103 - 84

def name_font(d, name):
    for size in range(15, 10, -1):
        f = font("segoeui.ttf", size)
        if d.textlength(name, font=f) / S <= NAME_MAX:
            return f
    return f

def check(d, s, x, y, color):
    d.line([(s(x), s(y)), (s(x + 4), s(y + 4)), (s(x + 12), s(y - 5))], fill=color, width=s(2.5), joint="curve")

def frame(th, f):
    im = Image.new("RGB", (W * S, H * S), th["bg"])
    d = ImageDraw.Draw(im)
    s = lambda v: round(v * S)
    d.text((s(X0), s(32)), "CoD-x: support status by game", font=f_title, fill=th["ink"])
    for i, st in enumerate(STAGES):
        cx = BAR_X + i * (CELL_W + GAP) + CELL_W / 2
        d.text((s(cx), s(91)), st, font=f_head, fill=th["muted"], anchor="mm")
    for r, (tag, name, client, level) in enumerate(GAMES):
        y = ROW_Y0 + r * ROW_H
        d.rounded_rectangle([s(X0), s(y + 7), s(X0 + 44), s(y + 51)], radius=s(7), fill=th["tag"])
        d.text((s(X0 + 22), s(y + 29)), tag, font=f_tag, fill=(255, 255, 255), anchor="mm")
        d.text((s(103), s(y + 22)), name, font=name_font(d, name), fill=th["ink"], anchor="ls")
        d.text((s(103), s(y + 44)), client, font=f_client, fill=th["muted"], anchor="ls")
        by = y + 20
        filled, done = row_state(r, level, f)
        for c in range(5):
            x = BAR_X + c * (CELL_W + GAP)
            d.rounded_rectangle([s(x), s(by), s(x + CELL_W), s(by + BAR_H)], radius=s(4), fill=th["empty"])
            amt = max(0.0, min(1.0, filled - c))
            if amt > 0:
                w = max(8, CELL_W * amt)
                d.rounded_rectangle([s(x), s(by), s(x + w), s(by + BAR_H)], radius=s(4), fill=COLORS[level])
        if done:
            label = STAGES[level - 1]
            tw = d.textlength(label, font=f_pill) / S
            d.rounded_rectangle([s(PILL_R - tw - 16), s(by), s(PILL_R), s(by + BAR_H)], radius=s(9), fill=COLORS[level])
            d.text((s(PILL_R - 8 - tw / 2), s(by + BAR_H / 2)), label, font=f_pill, fill=PILL_TEXT[level], anchor="mm")
            if level == len(STAGES):
                check(d, s, 930, by + BAR_H / 2, COLORS[level])
        d.line([s(X0), s(y + 58), s(916), s(y + 58)], fill=th["line"], width=S)
    return im.resize((W, H), Image.LANCZOS)

def render(name, th):
    last = max(r * ROW_DELAY + row_frames(g[3]) for r, g in enumerate(GAMES))
    frames = [frame(th, f) for f in range(last + 1)]
    durs = [600] + [FRAME_MS] * (last - 1) + [3500]
    pal = frames[-1].quantize(colors=128, method=Image.MEDIANCUT)
    q = [im.quantize(palette=pal, dither=Image.Dither.NONE) for im in frames]
    path = os.path.join(OUT, name)
    q[0].save(path, save_all=True, append_images=q[1:], duration=durs, loop=0, optimize=True, disposal=1)
    print(path, len(q), sum(durs))

def alt_text():
    return "CoD-x support status: " + ", ".join(f"{name} ({tag}) {STAGES[level - 1]}" for tag, name, _, level in GAMES)

def update_readme(alt):
    text = open(README, encoding="utf-8").read()
    new, n = re.subn(r'(<img src="docs/status\.gif"[^>]*?alt=")[^"]*(")', lambda m: m.group(1) + alt + m.group(2), text)
    if n:
        open(README, "w", encoding="utf-8", newline="").write(new)
    print("README alt updated" if n else "README image not found")

for name, th in THEMES.items():
    render(name, th)
alt = alt_text()
print(alt)
update_readme(alt)
