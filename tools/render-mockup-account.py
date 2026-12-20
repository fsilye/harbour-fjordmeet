#!/usr/bin/env python3
# Copyright (c) 2026 Frank Paul Silye
# SPDX-License-Identifier: GPL-3.0-or-later
# Draws docs/mockups/account.png (mockups I-K: my account, status, the way there).
# Usage: python3 tools/render-mockup-account.py docs/mockups/account.png
import sys, random
from PIL import Image, ImageDraw, ImageFont, ImageFilter
out = sys.argv[1]
S = 2; W, H = 270, 600; N = 3
BG = (12, 22, 44); HL = (120, 200, 240); PRI = (235, 238, 245); SEC = (150, 160, 180); LINE = (30, 42, 70)
CARD = (24, 38, 66); YEL = (250, 200, 60); RED = (225, 75, 75); GRN = (80, 190, 120); OUT = (36, 70, 110)
F = "/usr/share/fonts/truetype/noto/NotoSans-Regular.ttf"; FB = "/usr/share/fonts/truetype/noto/NotoSans-Bold.ttf"
def font(sz, b=False): return ImageFont.truetype(FB if b else F, int(sz*S))
def P(x): return int(round(x*S))
img = Image.new("RGB", (P(W*N), P(H)), BG); d = ImageDraw.Draw(img)
def text(x, y, s, f, c, a="la"): d.text((P(x), P(y)), s, font=f, fill=c, anchor=a)
def tw(s, f): return d.textlength(s, font=f) / S
def letter(x0, l): text(x0+8, 6, l, font(15), YEL)
def header(x0, t, y=18): text(x0+W-14, y, t, font(19), HL, "ra")
def sub(x0, t, y=44): text(x0+W-14, y, t, font(10), SEC, "ra")
def section(x0, y, t): text(x0+W-14, y, t, font(11), HL, "ra")
def pulley(x0): d.line([P(x0+W/2-20), P(2), P(x0+W/2+20), P(2)], fill=HL, width=P(1.5))
def hint(x0, s): text(x0+W/2, H-12, s, font(7.5), SEC, "mm")
def art(w, h, seed):
    r = random.Random(seed); sm = Image.new("RGB", (4, 4))
    pal = [(255,120,60),(250,200,60),(230,60,150),(120,60,220),(40,200,200),(60,160,80),(30,120,230)]
    for x in range(4):
        for y in range(4): sm.putpixel((x,y), r.choice(pal))
    return sm.resize((max(1,P(w)), max(1,P(h))), Image.BICUBIC).filter(ImageFilter.GaussianBlur(2*S))
def av(cx, cy, r, seed, border=None):
    a = art(2*r, 2*r, seed); m = Image.new("L", a.size, 0)
    ImageDraw.Draw(m).ellipse([0, 0, a.size[0]-1, a.size[1]-1], fill=255)
    if border: d.ellipse([P(cx-r-1.2), P(cy-r-1.2), P(cx+r+1.2), P(cy+r+1.2)], fill=border)
    img.paste(a, (P(cx-r), P(cy-r)), m)
def group_av(cx, cy, r, col):
    d.ellipse([P(cx-r), P(cy-r), P(cx+r), P(cy+r)], fill=col)
    # two heads
    for dx, s in ((-r*0.32, 0.26), (r*0.32, 0.26)):
        d.ellipse([P(cx+dx-r*s), P(cy-r*0.45), P(cx+dx+r*s), P(cy-r*0.45+2*r*s)], fill=PRI)
        d.pieslice([P(cx+dx-r*0.42), P(cy+r*0.05), P(cx+dx+r*0.42), P(cy+r*0.85)], 180, 360, fill=PRI)
def pill(x, y, s, col=HL, fg=(15, 25, 45)):
    f = font(8, True); w = max(tw(s, f) + 9, 15)
    d.rounded_rectangle([P(x-w), P(y), P(x), P(y+14)], radius=P(7), fill=col)
    text(x-w/2, y+7, s, f, fg, "mm"); return w
def phone_icon(cx, cy, s, col):
    # handset: two rounded ends joined by an arc
    d.arc([P(cx-s), P(cy-s), P(cx+s), P(cy+s)], 200, 340, fill=col, width=P(s*0.45))
    d.ellipse([P(cx-s*1.05), P(cy-s*0.35), P(cx-s*0.45), P(cy+s*0.3)], fill=col)
    d.ellipse([P(cx+s*0.45), P(cy-s*0.35), P(cx+s*1.05), P(cy+s*0.3)], fill=col)
def mic_icon(cx, cy, s, col, off=False):
    d.rounded_rectangle([P(cx-s*0.32), P(cy-s), P(cx+s*0.32), P(cy+s*0.2)], radius=P(s*0.32), fill=col)
    d.arc([P(cx-s*0.6), P(cy-s*0.5), P(cx+s*0.6), P(cy+s*0.5)], 20, 160, fill=col, width=P(1.3))
    d.line([P(cx), P(cy+s*0.5), P(cx), P(cy+s*0.85)], fill=col, width=P(1.3))
    if off: d.line([P(cx-s*0.8), P(cy-s), P(cx+s*0.8), P(cy+s*0.8)], fill=RED, width=P(1.8))
def cam_icon(cx, cy, s, col, off=False):
    d.rounded_rectangle([P(cx-s), P(cy-s*0.55), P(cx+s*0.4), P(cy+s*0.55)], radius=P(2), fill=col)
    d.polygon([(P(cx+s*0.4), P(cy)), (P(cx+s), P(cy-s*0.5)), (P(cx+s), P(cy+s*0.5))], fill=col)
    if off: d.line([P(cx-s), P(cy-s*0.8), P(cx+s), P(cy+s*0.8)], fill=RED, width=P(1.8))
def speaker_icon(cx, cy, s, col):
    d.polygon([(P(cx-s), P(cy-s*0.3)), (P(cx-s*0.5), P(cy-s*0.3)), (P(cx), P(cy-s*0.8)),
               (P(cx), P(cy+s*0.8)), (P(cx-s*0.5), P(cy+s*0.3)), (P(cx-s), P(cy+s*0.3))], fill=col)
    for r in (0.45, 0.8):
        d.arc([P(cx-s*r+s*0.1), P(cy-s*r), P(cx+s*r+s*0.1), P(cy+s*r)], 300, 60, fill=col, width=P(1.2))
def clip_icon(x, y, col=SEC):
    d.arc([P(x), P(y), P(x+7), P(y+13)], 0, 360, fill=col, width=P(1.3))
def send_icon(cx, cy, s, col):
    d.polygon([(P(cx-s), P(cy-s)), (P(cx+s), P(cy)), (P(cx-s), P(cy+s)), (P(cx-s*0.5), P(cy))], fill=col)
def heart(cx, cy, s, col):
    d.ellipse([P(cx-s), P(cy-s*0.8), P(cx), P(cy+s*0.2)], fill=col)
    d.ellipse([P(cx), P(cy-s*0.8), P(cx+s), P(cy+s*0.2)], fill=col)
    d.polygon([(P(cx-s*0.95), P(cy-s*0.15)), (P(cx+s*0.95), P(cy-s*0.15)), (P(cx), P(cy+s))], fill=col)
def thumb(cx, cy, s, col):
    d.rounded_rectangle([P(cx-s*0.3), P(cy-s*0.2), P(cx+s*0.8), P(cy+s*0.8)], radius=P(2), fill=col)
    d.rounded_rectangle([P(cx-s*0.15), P(cy-s), P(cx+s*0.3), P(cy)], radius=P(2), fill=col)
    d.rectangle([P(cx-s*0.85), P(cy-s*0.1), P(cx-s*0.45), P(cy+s*0.8)], fill=col)
def reaction(x, y, kind, n, mine=False):
    w = 30
    d.rounded_rectangle([P(x), P(y), P(x+w), P(y+15)], radius=P(7.5), fill=(40, 70, 105) if mine else CARD,
                        outline=HL if mine else None, width=P(1))
    (heart if kind == "h" else thumb)(x+9, y+7.5, 4.2, (240, 110, 130) if kind == "h" else YEL)
    text(x+22, y+7.5, str(n), font(8, True), PRI, "mm"); return w + 4
def check2(x, y, col):
    for dx in (0, 4):
        d.line([(P(x+dx), P(y+3)), (P(x+dx+2), P(y+5.5)), (P(x+dx+6), P(y))], fill=col, width=P(1.2))
def wrap(s, f, width):
    words, lines, cur = s.split(), [], ""
    for wd in words:
        t = (cur + " " + wd).strip()
        if tw(t, f) <= width: cur = t
        else: lines.append(cur); cur = wd
    if cur: lines.append(cur)
    return lines

EF = ImageFont.truetype("/usr/share/fonts/truetype/noto/NotoColorEmoji.ttf", 109)
def emoji(x, y, ch, size):
    t = Image.new("RGBA", (136, 128), (0, 0, 0, 0))
    ImageDraw.Draw(t).text((0, 0), ch, font=EF, embedded_color=True)
    t = t.crop(t.getbbox()).resize((P(size), P(size)), Image.LANCZOS)
    img.paste(t, (P(x), P(y)), t)
def dot(cx, cy, r, col): d.ellipse([P(cx-r), P(cy-r), P(cx+r), P(cy+r)], fill=col)
def row(x0, y, label, value, vcol=PRI):
    text(x0+14, y, label, font(10), SEC); text(x0+W-14, y, value, font(10), vcol, "ra")
def yesno(x0, y, label, ok):
    text(x0+14, y, label, font(10), PRI)
    if ok:
        d.line([(P(x0+W-24), P(y+7)), (P(x0+W-20), P(y+11)), (P(x0+W-13), P(y+2))], fill=GRN, width=P(1.6))
    else:
        d.line([(P(x0+W-23), P(y+2)), (P(x0+W-14), P(y+11))], fill=SEC, width=P(1.4))
        d.line([(P(x0+W-14), P(y+2)), (P(x0+W-23), P(y+11))], fill=SEC, width=P(1.4))
AWAY=(245,180,60); DND=(225,75,75); INV=(150,160,180)

# ---------- I: Min konto ----------
x0 = 0
letter(x0, "I"); pulley(x0); header(x0, "Min konto")
cx = x0 + W/2
av(cx, 100, 34, 11, border=BG); dot(cx+25, 125, 8, BG); dot(cx+25, 125, 6, GRN)
text(cx, 146, "Frank Silye", font(15, True), PRI, "mm")
text(cx, 165, "frank · sky.example.no", font(9), SEC, "mm")
# status card
d.rounded_rectangle([P(x0+14), P(182), P(x0+W-14), P(232)], radius=P(8), fill=CARD)
dot(x0+28, 197, 4.5, GRN); text(x0+38, 197, "Tilgjengelig", font(10, True), PRI, "lm")
text(x0+W-24, 197, "Endre", font(9), HL, "rm")
emoji(x0+23, 210, "🌴", 12)
text(x0+38, 217, "På ferie til mandag", font(9), SEC, "lm")
text(x0+W-24, 217, "til man. 08:00", font(8), SEC, "rm")
section(x0, 248, "Server")
row(x0, 268, "Adresse", "sky.example.no")
row(x0, 288, "Nextcloud", "31.0.4")
row(x0, 308, "Talk", "21.1.2")
row(x0, 328, "Varsler", "Push (notify_push)", HL)
section(x0, 356, "Lagring")
d.rounded_rectangle([P(x0+14), P(378), P(x0+W-14), P(384)], radius=P(3), fill=LINE)
d.rounded_rectangle([P(x0+14), P(378), P(x0+14+(W-28)*0.21), P(384)], radius=P(3), fill=HL)
text(x0+14, 390, "2,1 GB av 10 GB brukt", font(9), SEC)
text(x0+W-14, 390, "Talk-mappen: 340 MB", font(9), SEC, "ra")
section(x0, 418, "Tillatt på serveren")
yesno(x0, 436, "Samtaler med lyd og video", True)
yesno(x0, 456, "Nye samtaler", True)
yesno(x0, 476, "Deling av filer", True)
yesno(x0, 496, "Signalserver (HPB)", False)
text(x0+W-14, 516, "Alle Talk-funksjoner ›", font(9), HL, "ra")
d.rounded_rectangle([P(cx-60), P(540), P(cx+60), P(564)], radius=P(12), outline=PRI, width=P(1))
text(cx, 552, "Logg ut", font(10), PRI, "mm")
hint(x0, "Dra ned: Oppdater · Åpne kontoen i nettleseren")

# ---------- J: Status ----------
x0 = W
letter(x0, "J"); header(x0, "Status"); sub(x0, "Vises for andre i Talk")
opts = [("Tilgjengelig", GRN, True, ""), ("Borte", AWAY, False, ""),
        ("Ikke forstyrr", DND, False, "Varsler uten lyd, også på telefonen"),
        ("Usynlig", INV, False, "Ser frakoblet ut for andre")]
y = 76
for name, col, on, note in opts:
    if on: d.rounded_rectangle([P(x0+8), P(y-6), P(x0+W-8), P(y+(30 if note else 20))], radius=P(6), fill=(30,52,88))
    dot(x0+24, y+5, 5, col)
    text(x0+38, y+5, name, font(11, on), HL if on else PRI, "lm")
    if note: text(x0+38, y+20, note, font(8.5), SEC, "lm")
    y += 42 if note else 32
section(x0, y+6, "Statusmelding")
yy = y + 30
emoji(x0+14, yy, "🌴", 16)
d.line([P(x0+38), P(yy+20), P(x0+W-14), P(yy+20)], fill=HL, width=P(1))
text(x0+40, yy+8, "På ferie til mandag", font(10.5), PRI, "lm")
text(x0+W-16, yy+8, "×", font(13), SEC, "rm")
yy += 38
for col, s, t in [("📅","I møte","1 time"), ("🚌","På vei","30 minutter"),
                  ("🤒","Syk","I dag"), ("🏡","Jobber hjemme","I dag")]:
    emoji(x0+14, yy, col, 16)
    text(x0+40, yy+8, s, font(10), PRI, "lm"); text(x0+W-14, yy+8, t, font(9), SEC, "rm")
    yy += 28
yy += 8
text(x0+14, yy, "Fjern etter", font(10), PRI); text(x0+W-14, yy, "Mandag 08:00", font(10), HL, "ra")
yy += 34
d.rounded_rectangle([P(x0+W/2-60), P(yy), P(x0+W/2+60), P(yy+24)], radius=P(12), fill=HL)
text(x0+W/2, yy+12, "Lagre", font(10, True), BG, "mm")
hint(x0, "Fra serverens user_status · samme som i Talk på nettet")

# ---------- K: Inngang ----------
x0 = 2*W
# pulley menu open over the conversation list
d.rectangle([P(x0), P(0), P(x0+W), P(150)], fill=(18,34,62))
for i, (t, hl) in enumerate([("Om FjordMeet", False), ("Innstillinger", False), ("Min konto", True)]):
    text(x0+W/2, 34+i*34, t, font(12), HL if hl else PRI, "mm")
d.line([P(x0+W/2-20), P(148), P(x0+W/2+20), P(148)], fill=HL, width=P(1.5))
letter(x0, "K")
# list header with own avatar
av(x0+28, 182, 13, 11); dot(x0+38, 193, 5.5, (18,34,62) if False else BG); dot(x0+38, 193, 4, GRN)
text(x0+48, 176, "Frank Silye", font(10, True), PRI); text(x0+48, 190, "Tilgjengelig · På ferie", font(8), SEC)
header(x0, "Samtaler", 170)
y = 222
for seed, nm, last, n in [(3, "Prosjekt Fjord", "Kari: Ser dere klokka 10?", 2), (5, "Ola Berg", "Takk!", 0), (8, "Familien", "Mamma: Bilde", 1)]:
    av(x0+30, y+14, 15, seed)
    text(x0+54, y+3, nm, font(10.5, n > 0), PRI); text(x0+54, y+19, last, font(9), SEC)
    if n: pill(x0+W-14, y+6, str(n))
    y += 44
d.rounded_rectangle([P(x0+14), P(380), P(x0+W-14), P(470)], radius=P(8), fill=CARD)
for i, s in enumerate(["Trykk på bildet ditt øverst, eller", "«Min konto» i nedtrekksmenyen.",
                       "Prikken viser statusen din: grønn,", "gul (borte), rød (ikke forstyrr)."]):
    text(x0+W/2, 398+i*18, s, font(9), PRI, "mm")
emoji(x0+W/2-34, 476, "🌴", 0.01) if False else None
text(x0+W/2, 500, "Ikke forstyrr i Innstillinger og status her", font(8.5), SEC, "mm")
text(x0+W/2, 516, "er det samme valget – de følger hverandre.", font(8.5), SEC, "mm")
hint(x0, "Veien til kontoen fra samtalelisten")
img.save(out)
