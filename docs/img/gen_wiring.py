#!/usr/bin/env python3
"""Usage: python3 docs/img/gen_wiring.py docs/img

Generate wiring diagrams (SVG) for Heltec WiFi LoRa 32 V2, top view, USB on the left.

Pin order verified against espboards.dev pinout (USB up: RST side = GND 5V Vext ...,
PRG side = GND 3V3 3V3 ...). Rotated so USB is on the left: PRG side on top, RST side bottom.
"""
import sys

PRG_ROW = ["GND", "3V3", "3V3", "36", "37", "38", "39", "34", "35",
           "32", "33", "25", "26", "27", "14", "12", "13", "21"]
RST_ROW = ["GND", "5V", "Vext", "Vext", "RX", "TX", "RST", "0", "22",
           "19", "23", "18", "5", "15", "2", "4", "17", "16"]

PITCH = 36
X0 = 150            # pin 1 (USB end)
BW, BH = 720, 330   # board size (approx. 50 x 25.5 mm at 14.3 px/mm)
FONT = "DejaVu Sans, Arial, Helvetica, sans-serif"

YELLOW, BLACK, RED, WHITE = "#f2c200", "#1a1a1a", "#d62020", "#ffffff"


def px(i):
    return X0 + i * PITCH


def board(by, used):
    """Board with top-left corner at (110, by). used: {(row, idx): colour}."""
    bx = 110
    top_y, bot_y = by + 22, by + BH - 22
    o, lab = [], []
    o.append(f'<rect x="{bx}" y="{by}" width="{BW}" height="{BH}" rx="10" fill="#f4f4f1" stroke="#9a9a92" stroke-width="2"/>')
    # micro USB on the left edge
    o.append(f'<rect x="{bx-26}" y="{by+BH/2-34}" width="62" height="68" rx="4" fill="#c9c9c9" stroke="#808080" stroke-width="2"/>')
    o.append(f'<text x="{bx-50}" y="{by+BH/2+5}" font-size="15" text-anchor="end" fill="#333">USB</text>')
    # buttons
    for label, y in (("PRG", by + 62), ("RST", by + BH - 62)):
        o.append(f'<rect x="{bx+52}" y="{y-17}" width="34" height="34" rx="3" fill="#8e8e8e" stroke="#555"/>')
        o.append(f'<circle cx="{bx+69}" cy="{y}" r="10" fill="#3c3c44"/>')
        o.append(f'<text x="{bx+96}" y="{y+6}" font-size="17" font-weight="bold" fill="#222">{label}</text>')
    # OLED
    o.append(f'<rect x="{bx+175}" y="{by+58}" width="440" height="{BH-116}" rx="6" fill="#dfe3e8" stroke="#b5bcc4" stroke-width="2"/>')
    o.append(f'<rect x="{bx+200}" y="{by+75}" width="390" height="{BH-150}" fill="#15161a"/>')
    o.append(f'<text x="{bx+395}" y="{by+BH/2-4}" font-size="18" text-anchor="middle" fill="#8a8f99">Display</text>')
    o.append(f'<text x="{bx+395}" y="{by+BH/2+20}" font-size="13" text-anchor="middle" fill="#6a6f79">Heltec WiFi LoRa 32 V2</text>')
    # antenna socket (U.FL) on the right
    ax, ay = bx + BW - 40, by + BH / 2
    o.append(f'<circle cx="{ax}" cy="{ay}" r="13" fill="#d4a017" stroke="#8a6a0a" stroke-width="2"/><circle cx="{ax}" cy="{ay}" r="4" fill="#333"/>')
    o.append(f'<text x="{bx+BW+12}" y="{ay+5}" font-size="15" fill="#333">Antenne</text>')
    # pins and labels
    for row, names, y, ly in (("prg", PRG_ROW, top_y, top_y - 34), ("rst", RST_ROW, bot_y, bot_y + 44)):
        for i, n in enumerate(names):
            x = px(i)
            col = used.get((row, i))
            if col:
                o.append(f'<circle cx="{x}" cy="{y}" r="12" fill="#ffffff" stroke="#e0301e" stroke-width="3"/>')
            o.append(f'<circle cx="{x}" cy="{y}" r="7.5" fill="#c8a24a" stroke="#7a6020" stroke-width="1.5"/>')
            if col:
                w = 10 + 8.5 * len(n)
                lab.append(f'<rect x="{x-w/2}" y="{ly-15}" width="{w}" height="21" rx="4" fill="#fff6c8" stroke="#e0301e" stroke-width="1.5"/>')
                lab.append(f'<text x="{x}" y="{ly}" font-size="14" font-weight="bold" text-anchor="middle" fill="#000">{n}</text>')
            else:
                o.append(f'<text x="{x}" y="{ly}" font-size="12.5" text-anchor="middle" fill="#666">{n}</text>')
        for i in (0, 17):
            nr_y = ly + (15 if row == "rst" else -15)
            o.append(f'<text x="{px(i)}" y="{nr_y}" font-size="11" text-anchor="middle" fill="#999">{i+1}</text>')
    return "\n".join(o), "\n".join(lab), top_y, bot_y


def wire(d, colour, plug_at=()):
    """Wire path with dark outline (so white/yellow stay visible), plus plug boxes."""
    o = [f'<path d="{d}" fill="none" stroke="#333" stroke-width="9" stroke-linecap="round" stroke-linejoin="round"/>',
         f'<path d="{d}" fill="none" stroke="{colour}" stroke-width="6" stroke-linecap="round" stroke-linejoin="round"/>']
    for (x, y, vertical) in plug_at:
        if vertical:
            o.append(f'<rect x="{x-8}" y="{y-14}" width="16" height="28" rx="2" fill="#222"/>')
        else:
            o.append(f'<rect x="{x-14}" y="{y-8}" width="28" height="16" rx="2" fill="#222"/>')
    return "\n".join(o)


def svg(w, h, title, body):
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {w} {h}" width="{w}" height="{h}" '
            f'font-family="{FONT}">\n<title>{title}</title>\n'
            f'<rect width="{w}" height="{h}" fill="#ffffff"/>\n{body}\n</svg>\n')


def buzzer():
    W, H = 1000, 800
    by = 140
    b, pin_labels, top_y, bot_y = board(by, {("rst", 0): BLACK, ("rst", 16): YELLOW})
    o = [f'<text x="40" y="44" font-size="26" font-weight="bold" fill="#111">Summer anschliessen</text>',
         f'<text x="40" y="74" font-size="16" fill="#444">Heltec V2, Blick auf die Seite mit dem Display, USB links. Nur 2 Drähte.</text>',
         b]
    # KY-006 module below the board, pins on its top edge: "-", middle, "S"
    mx, my = px(16) - 100, 640
    pin_minus, pin_mid, pin_s = mx + 40, mx + 70, mx + 100
    o.append(f'<rect x="{mx}" y="{my}" width="200" height="110" rx="6" fill="#1d1d1d" stroke="#000"/>')
    o.append(f'<circle cx="{mx+150}" cy="{my+58}" r="36" fill="#0c0c0c" stroke="#444" stroke-width="2"/><circle cx="{mx+150}" cy="{my+58}" r="6" fill="#333"/>')
    for x, lab in ((pin_minus, "−"), (pin_mid, ""), (pin_s, "S")):
        o.append(f'<rect x="{x-3}" y="{my-26}" width="6" height="28" fill="#c8a24a"/>')
        if lab:
            o.append(f'<text x="{x}" y="{my+30}" font-size="20" font-weight="bold" text-anchor="middle" fill="#fff">{lab}</text>')
    o.append(f'<text x="{mx+100}" y="{my+100}" font-size="12" text-anchor="middle" fill="#bbb">KY-006</text>')
    o.append(f'<text x="{mx+215}" y="{my+40}" font-size="15" fill="#333">Summer</text>')
    o.append(f'<text x="{mx+215}" y="{my+60}" font-size="13" fill="#666">(passiv)</text>')
    o.append(f'<text x="{pin_mid}" y="{my-40}" font-size="13" text-anchor="middle" fill="#666">frei</text>')
    # wires: plug ends at the pins
    x17, x1 = px(16), px(0)
    ytop = my - 26
    o.append(wire(f"M {x17} {bot_y} L {pin_s} {ytop}",
                  YELLOW, [(x17, bot_y, True), (pin_s, ytop, True)]))
    o.append(wire(f"M {x1} {bot_y} L {x1} {bot_y+120} Q {x1} {bot_y+140} {x1+20} {bot_y+140} L {pin_minus-20} {bot_y+140} Q {pin_minus} {bot_y+140} {pin_minus} {bot_y+160} L {pin_minus} {ytop}",
                  BLACK, [(x1, bot_y, True), (pin_minus, ytop, True)]))
    # callouts
    o.append(pin_labels)
    o.append(f'<text x="{x1+14}" y="{bot_y+170}" font-size="16" fill="#111"><tspan font-weight="bold">schwarz:</tspan> Summer „−“ → GND</text>')
    o.append(f'<text x="{x1+14}" y="{bot_y+190}" font-size="14" fill="#444">1. Pin der Reihe auf der RST-Seite (beim USB)</text>')
    o.append(f'<text x="{x1+14}" y="{bot_y+226}" font-size="16" fill="#111"><tspan font-weight="bold">gelb:</tspan> Summer „S“ → GPIO 17</text>')
    o.append(f'<text x="{x1+14}" y="{bot_y+246}" font-size="14" fill="#444">gleiche Reihe, 17. Pin = zweitletzter beim Antennen-Ende</text>')
    o.append(f'<text x="{x1+14}" y="{bot_y+282}" font-size="13" fill="#a01010">Nicht daneben: 16 und 4 gehören zum Display.</text>')
    return svg(W, H, "Summer am Heltec V2 anschliessen", "\n".join(o))


def cardkb():
    W, H = 1000, 760
    by = 250
    b, lab, top_y, bot_y = board(by, {("prg", 0): BLACK, ("prg", 1): RED, ("prg", 9): WHITE, ("prg", 10): YELLOW})
    o = [f'<text x="40" y="44" font-size="26" font-weight="bold" fill="#111">CardKB-Tastatur anschliessen (optional)</text>',
         f'<text x="40" y="74" font-size="16" fill="#444">Heltec V2, Blick auf die Seite mit dem Display, USB links. Kabel „Grove auf Dupont“, 4 Drähte.</text>',
         b]
    # CardKB card on the top right
    cx, cy, cw, ch = 700, 100, 240, 100
    o.append(f'<rect x="{cx}" y="{cy}" width="{cw}" height="{ch}" rx="8" fill="#2b2d31" stroke="#000"/>')
    for r in range(4):
        for c in range(10 - (r == 3) * 2):
            o.append(f'<rect x="{cx+40+c*19}" y="{cy+14+r*20}" width="14" height="14" rx="2" fill="#4a4d55"/>')
    o.append(f'<rect x="{cx-8}" y="{cy+18}" width="22" height="64" rx="2" fill="#f0f0f0" stroke="#888"/>')
    o.append(f'<text x="{cx+cw/2}" y="{cy+ch+22}" font-size="15" text-anchor="middle" fill="#333">CardKB</text>')
    # lanes: black, red, white, yellow (top -> bottom) so nothing crosses
    lanes = [(BLACK, 0, cy + 28, "schwarz", "GND"),
             (RED, 1, cy + 42, "rot", "3V3 – nicht 5V!"),
             (WHITE, 9, cy + 56, "weiss", "GPIO 32"),
             (YELLOW, 10, cy + 70, "gelb", "GPIO 33")]
    for col, idx, ly, name, target in lanes:
        x = px(idx)
        o.append(wire(f"M {cx-8} {ly} L {x+14} {ly} Q {x} {ly} {x} {ly+14} L {x} {top_y}", col, [(x, top_y, True)]))
    o.append(lab)
    t = bot_y + 82
    o.append(f'<g font-size="16" fill="#111">'
             f'<text x="40" y="{t}"><tspan font-weight="bold">schwarz</tspan> → GND (1. Pin)</text>'
             f'<text x="40" y="{t+24}"><tspan font-weight="bold">rot</tspan> → 3V3 (2. Pin) – <tspan fill="#a01010" font-weight="bold">nicht an 5V!</tspan></text>'
             f'<text x="40" y="{t+48}"><tspan font-weight="bold">weiss</tspan> → GPIO 32 (10. Pin)</text>'
             f'<text x="40" y="{t+72}"><tspan font-weight="bold">gelb</tspan> → GPIO 33 (11. Pin)</text>'
             f'</g>')
    o.append(f'<text x="420" y="{t}" font-size="14" fill="#444">Alle vier in der Reihe auf der PRG-Seite.</text>')
    o.append(f'<text x="420" y="{t+24}" font-size="14" fill="#444">Die Tastatur wird beim Einschalten von selbst erkannt.</text>')
    return svg(W, H, "CardKB am Heltec V2 anschliessen", "\n".join(o))


if __name__ == "__main__":
    out = sys.argv[1]
    open(f"{out}/anschluss-summer.svg", "w").write(buzzer())
    open(f"{out}/anschluss-cardkb.svg", "w").write(cardkb())
