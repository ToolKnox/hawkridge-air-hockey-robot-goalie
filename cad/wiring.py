"""Wiring diagram generator (our own SVG) and the single pin map the firmware spec and the build guide must carry.
Run from cad/: ../../../.tools/cq-venv/bin/python wiring.py  -> ../docs/wiring.svg; asserts that docs/firmware-spec.md
and docs/build-guide.md contain every PINS row verbatim (prints WIRING OK)."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DOCS = os.path.join(HERE, "..", "docs")

# (signal, ESP32-S3 GPIO, goes to, note)
PINS = [
    ("MUX_SIG_A", 4, "row A mux SIG", "ADC1_CH3, row A (centre line) sensors"),
    ("MUX_SIG_B", 5, "row B mux SIG", "ADC1_CH4, row B sensors"),
    ("MUX_S0", 6, "both muxes S0", "shared select lines"),
    ("MUX_S1", 7, "both muxes S1", "shared select lines"),
    ("MUX_S2", 15, "both muxes S2", "shared select lines"),
    ("MUX_S3", 16, "both muxes S3", "shared select lines"),
    ("IR_EMIT", 17, "MOSFET module 1 SIG", "switches the 4 emitter strings (12 V)"),
    ("FAN_PWM", 18, "MOSFET module 2 SIG", "blower, 1 kHz PWM, duty capped"),
    ("STEP", 10, "TMC2209 STEP", ""),
    ("DIR", 11, "TMC2209 DIR", ""),
    ("EN", 12, "TMC2209 EN", "active low; 10 k pull-up to 3V3 = motor off at boot"),
    ("HOME", 13, "endstop NC to GND", "input pull-up; HIGH = pressed or broken wire"),
    ("GOAL_ROBOT", 14, "robot-end beam receiver OUT", "input pull-up; LOW = beam broken"),
    ("GOAL_PLAYER", 21, "player-end beam receiver OUT", "input pull-up; LOW = beam broken"),
    ("BTN_GO", 9, "GO/STOP button to GND", "input pull-up"),
]


def row(p):
    return f"| {p[0]} | GPIO{p[1]} | {p[2]} | {p[3]} |"


def svg():
    W, H = 1180, 760
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{W}" height="{H}" viewBox="0 0 {W} {H}" '
         'font-family="Helvetica, Arial, sans-serif" font-size="13">',
         f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
         '<text x="20" y="30" font-size="20" font-weight="bold">Air hockey robot goalie: wiring</text>']

    def blk(x, y, w, h, title, lines, fill):
        o.append(f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="6" fill="{fill}" stroke="#333"/>')
        o.append(f'<text x="{x + 8}" y="{y + 18}" font-weight="bold">{title}</text>')
        for k, t in enumerate(lines):
            o.append(f'<text x="{x + 8}" y="{y + 36 + 16 * k}">{t}</text>')

    def wire(x0, y0, x1, y1, c="#333", lab=None):
        o.append(f'<polyline points="{x0},{y0} {(x0 + x1) / 2},{y0} {(x0 + x1) / 2},{y1} {x1},{y1}" fill="none" '
                 f'stroke="{c}" stroke-width="2"/>')
        if lab:  # label on the left end segment, so it stays in the gap between blocks
            o.append(f'<text x="{min(x0, x1) + 4}" y="{(y0 if x0 < x1 else y1) - 4}" fill="{c}">{lab}</text>')

    blk(430, 60, 300, 330, "ESP32-S3-DevKitC-1", [f"GPIO{p[1]:<3} {p[0]}" for p in PINS] + ["5V pin  &lt;- buck 5 V (via 1N5819)",
                                                                                       "3V3     -&gt; muxes, sensors, EN pull-up"],
        "#e8f0ff")
    blk(40, 60, 300, 150, "Row A + row B sensor strips", ["24 x TCRT5000 (4 strips of 6)", "emitters: 4 strings of 6 + 220 ohm",
                                                           "  from 12 V, low side via MOSFET 1",
                                                           "detectors: collector 3V3, emitter", "  -&gt; 4.7 k to GND -&gt; mux channel 0-11"],
        "#f4f4f4")
    blk(40, 240, 300, 110, "2 x CD74HC4067 mux", ["VCC 3V3, GND, EN to GND", "S0-S3 shared (GPIO 6 7 15 16)",
                                                 "SIG A -&gt; GPIO4, SIG B -&gt; GPIO5"], "#f4f4f4")
    blk(40, 380, 300, 130, "MOSFET modules (AOD4184)", ["1: IR_EMIT GPIO17, load = emitter strings",
                                                       "2: FAN_PWM GPIO18, load = 9733 blower",
                                                       "V+ 12 V, GND common, 1N5819 across", "the blower (stripe to +12 V)"], "#f4f4f4")
    blk(820, 60, 320, 150, "TMC2209 carrier + NEMA17", ["VM 12 V + 100 uF 35 V, GND", "VIO 3V3, MS1 = MS2 = GND (1/8)",
                                                        "STEP GPIO10, DIR GPIO11, EN GPIO12", "A1 A2 B1 B2 -&gt; motor coils",
                                                        "Vref for 1.0 A RMS (guide step)"], "#fff2e0")
    blk(820, 240, 320, 120, "Switch, beams, button", ["HOME: SS-5GL C to GND, NC to GPIO13", "beam RX OUT -&gt; GPIO14 / GPIO21",
                                                      "beam TX + RX: 3V3 and GND", "GO/STOP: GPIO9 to GND"], "#fff2e0")
    blk(820, 400, 320, 150, "Power", ["12 V 5 A plug-in adapter -&gt; DC jack", "-&gt; KCD11 rocker -&gt; 12 V bus:",
                                      "  TMC2209 VM, MOSFET loads, buck IN", "MP1584 buck set to 5.0 V -&gt; 1N5819",
                                      "  -&gt; DevKit 5V pin. No mains anywhere.", "Rocker off before plugging USB."], "#ffe8e8")
    wire(340, 130, 430, 130, "#2a7", "sensor rows")
    wire(340, 290, 430, 110, "#2a7", "SIG, S0-S3")
    wire(340, 440, 430, 210, "#a52", "GPIO17/18")
    wire(730, 230, 820, 130, "#25a", "STEP DIR EN")
    wire(730, 300, 820, 290, "#25a", "inputs")
    wire(820, 470, 730, 370, "#c22", "5 V")
    o.append('<text x="20" y="740" font-size="12">Designed by Hawkridge. Pin map = docs/firmware-spec.md = '
             'docs/build-guide.md (checked by cad/wiring.py).</text>')
    o.append("</svg>")
    return "\n".join(o)


if __name__ == "__main__":
    open(os.path.join(DOCS, "wiring.svg"), "w").write(svg())
    gp = sorted(p[1] for p in PINS)
    assert len(set(gp)) == len(gp), "duplicate GPIO"
    assert not set(gp) & {0, 3, 19, 20, 45, 46}, "strapping / USB pin used"
    bad = []
    for f in ("firmware-spec.md", "build-guide.md"):
        p = os.path.join(DOCS, f)
        t = open(p).read() if os.path.exists(p) else ""
        bad += [(f, r) for r in map(row, PINS) if r not in t]
    if "--svg-only" in sys.argv:
        print("svg written")
    elif bad:
        print("WIRING MISMATCH", len(bad))
        for b in bad[:5]:
            print(" ", b)
        sys.exit(1)
    else:
        print("WIRING OK", len(PINS), "pins")
    print("\n".join(map(row, PINS)))
