#!/usr/bin/env python3
"""Render SVG mockups of the three screens into docs/img/.

These are NOT photographs. They are drawn from the same layout constants and
palette the firmware uses (main/ui/ui.h, ui_weather.c, weather_icon.c), so they
show what the code lays out rather than what a camera saw. Regenerate with:

    python tools/gen_mockups.py
"""
import os

W, H = 800, 480
OUT = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "docs", "img")

# ---- palette (main/ui/ui.h) -------------------------------------------------
BG      = "#0F172A"
CARD    = "#1E293B"
CARD_HI = "#334155"
TEXT    = "#F1F5F9"
MUTED   = "#94A3B8"
ACCENT  = "#38BDF8"
WARM    = "#FBBF24"
COOL    = "#60A5FA"
DAYOFF  = "#FF6B6B"
MINT    = "#4ADE80"
CYAN    = "#22D3EE"
VIOLET  = "#C4B5FD"
ORANGE  = "#FB923C"

STAT_COLORS = [ORANGE, CYAN, MINT, VIOLET, COOL, WARM]

FONT = "Segoe UI,Roboto,Helvetica,Arial,sans-serif"

# ---- sky tints (main/ui/weather_icon.c) -------------------------------------
SKY = {
    "sun":     ("#1E88E5", "#7FD1F5"),
    "partly":  ("#2B84D8", "#86C8EE"),
    "moon":    ("#111B3A", "#2E4372"),
    "cloud":   ("#46608A", "#8AA4C4"),
    "rain":    ("#27486F", "#5B85B4"),
    "drizzle": ("#2F5580", "#6E9AC4"),
    "storm":   ("#1B2440", "#44507A"),
}


def esc(s):
    return s.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


class Svg:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.parts = []
        self.defs = []

    def rect(self, x, y, w, h, fill, r=0, opacity=None, stroke=None):
        o = f' opacity="{opacity}"' if opacity is not None else ""
        s = f' stroke="{stroke}" stroke-width="1"' if stroke else ""
        self.parts.append(
            f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="{r}" fill="{fill}"{o}{s}/>')

    def circle(self, cx, cy, r, fill, opacity=None):
        o = f' opacity="{opacity}"' if opacity is not None else ""
        self.parts.append(f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="{fill}"{o}/>')

    def polyline(self, points, stroke, width=3):
        coords = " ".join(f"{x},{y}" for x, y in points)
        self.parts.append(
            f'<polyline points="{coords}" fill="none" stroke="{stroke}" '
            f'stroke-width="{width}" stroke-linecap="round" stroke-linejoin="round"/>')

    def text(self, x, y, s, size, fill, anchor="start", weight="400"):
        self.parts.append(
            f'<text x="{x}" y="{y}" font-family="{FONT}" font-size="{size}" '
            f'font-weight="{weight}" fill="{fill}" text-anchor="{anchor}">{esc(s)}</text>')

    def grad(self, name, c1, c2):
        self.defs.append(
            f'<linearGradient id="{name}" x1="0" y1="0" x2="0" y2="1">'
            f'<stop offset="0" stop-color="{c1}"/><stop offset="1" stop-color="{c2}"/>'
            f'</linearGradient>')

    def render(self):
        defs = f"<defs>{''.join(self.defs)}</defs>" if self.defs else ""
        return (f'<svg xmlns="http://www.w3.org/2000/svg" width="{self.w}" height="{self.h}" '
                f'viewBox="0 0 {self.w} {self.h}">{defs}'
                f'<rect width="{self.w}" height="{self.h}" fill="{BG}"/>'
                + "".join(self.parts) + "</svg>")


def cloud(svg, x, y, w, fill):
    """Three puffs on a slab, matching draw_cloud() proportions."""
    h = w * 0.62
    slab = h * 0.45
    svg.rect(x, y + h - slab, w, slab, fill, r=slab / 2)
    svg.circle(x + w * 0.18 + w * 0.275, y + w * 0.275, w * 0.275, fill)
    svg.circle(x + w * 0.58 + w * 0.20, y + h * 0.22 + w * 0.20, w * 0.20, fill)
    svg.circle(x + w * 0.17, y + h * 0.28 + w * 0.17, w * 0.17, fill)


def icon(svg, kind, x, y, s, idx):
    """Weather glyph on its sky tile, mirroring weather_icon_create()."""
    key = {"sun": "sun", "partly": "partly", "moon": "moon", "cloud": "cloud",
           "rain": "rain", "drizzle": "drizzle", "storm": "storm"}[kind]
    gid = f"sky{idx}"
    svg.grad(gid, *SKY[key])
    svg.rect(x, y, s, s, f"url(#{gid})", r=s / 5)

    if kind == "sun":
        r = s * 0.22
        cx, cy = x + s / 2, y + s / 2
        svg.circle(cx, cy, r * 1.25, "#FFF06B", opacity="0.30")
        ray_l, ray_t, gap = r * 0.70, max(2, r * 0.32), r * 0.40
        svg.rect(cx - ray_t / 2, cy - r - gap - ray_l, ray_t, ray_l, "#FFE066", r=ray_t / 2)
        svg.rect(cx - ray_t / 2, cy + r + gap, ray_t, ray_l, "#FFE066", r=ray_t / 2)
        svg.rect(cx - r - gap - ray_l, cy - ray_t / 2, ray_l, ray_t, "#FFE066", r=ray_t / 2)
        svg.rect(cx + r + gap, cy - ray_t / 2, ray_l, ray_t, "#FFE066", r=ray_t / 2)
        svg.grad(f"sund{idx}", "#FFF06B", "#FF8A00")
        svg.circle(cx, cy, r, f"url(#sund{idx})")
        return

    if kind == "moon":
        cx, cy, r = x + s * 0.53, y + s * 0.45, s * 0.22
        svg.circle(cx, cy, r, "#FFFDF5")
        svg.circle(cx + r * 0.52, cy - r * 0.28, r * 0.88, SKY["moon"][0])
        return

    svg.grad(f"cl{idx}", "#FFFFFF", "#BFD4EE")
    white = f"url(#cl{idx})"

    if kind == "partly":
        r = s * 0.15
        cx, cy = x + s * 0.34, y + s * 0.32
        svg.circle(cx, cy, r * 1.25, "#FFF06B", opacity="0.30")
        svg.grad(f"sund{idx}", "#FFF06B", "#FF8A00")
        svg.circle(cx, cy, r, f"url(#sund{idx})")
        cloud(svg, x + s * 0.20, y + s * 0.42, s * 0.72, white)
    elif kind == "cloud":
        svg.grad(f"st{idx}", "#93A9C9", "#5C7397")
        cloud(svg, x + s * 0.26, y + s * 0.14, s * 0.60, f"url(#st{idx})")
        cloud(svg, x + s * 0.04, y + s * 0.34, s * 0.74, white)
    elif kind == "storm":
        svg.grad(f"st{idx}", "#93A9C9", "#5C7397")
        cloud(svg, x + s * 0.12, y + s * 0.06, s * 0.76, f"url(#st{idx})")
        svg.text(x + s / 2, y + s * 0.86, "⚡", s * 0.34, "#FFE83D", anchor="middle")
    else:  # rain / drizzle
        n = 3 if kind == "rain" else 2
        cloud(svg, x + s * 0.12, y + s * 0.08, s * 0.76, white)
        svg.grad(f"rn{idx}", "#9BE3FF", "#0284C7")
        span, left = s * 0.72, x + s * 0.14
        slot = span / n
        dw = max(3, slot * 0.26)
        for i in range(n):
            dx = left + slot * i + slot / 2 - dw / 2
            dy = y + s * 0.60 + (dw * 1.5 if i % 2 else 0)
            svg.rect(dx, dy, dw, dw * 3, f"url(#rn{idx})", r=dw / 2)


def header(svg, city, region, clock, date, link):
    svg.text(24, 32, city, 28, TEXT, weight="600")
    svg.text(24, 51, region, 14, MUTED)
    svg.text(400, 32, clock, 28, TEXT, anchor="middle", weight="600")
    svg.text(400, 52, date, 14, MUTED, anchor="middle")
    svg.text(650, 26, link, 16, MUTED, anchor="end")
    svg.text(650, 47, "Updated 14:00", 12, MUTED, anchor="end")
    for bx, glyph in ((664, "↻"), (724, "⚙")):
        svg.rect(bx, 10, 52, 40, CARD, r=10)
        svg.text(bx + 26, 36, glyph, 18, TEXT, anchor="middle")


def temperature_color(value):
    if value <= 5:
        return COOL
    if value <= 15:
        return CYAN
    if value >= 28:
        return ORANGE
    if value >= 22:
        return WARM
    return TEXT


def condition_color(kind):
    if kind in ("sun", "partly"):
        return WARM
    if kind in ("rain", "drizzle", "snow"):
        return CYAN
    if kind in ("storm", "moon"):
        return VIOLET
    return ACCENT


def current_card(svg, kind, temp, condition, stats, hourly, chart=False):
    accent = condition_color(kind)
    svg.rect(12, 64, 776, 210, CARD, r=14)
    svg.rect(30, 64, 740, 3, accent, r=2)
    icon(svg, kind, 36, 82, 88, 0)
    svg.text(132, 124, f"{temp}°", 48, temperature_color(temp), weight="600")
    svg.text(132, 164, condition, 24, accent)

    for i, (name, value) in enumerate(stats):
        x = 12 + i * (776 / 6)
        svg.rect(x + 4, 201, 776 / 6 - 8, 64, STAT_COLORS[i], r=10, opacity="0.22")
        svg.rect(x + (776 / 6 - 22) / 2, 208, 22, 3, STAT_COLORS[i], r=2)
        svg.text(x + 776 / 12, 228, name, 12, MUTED, anchor="middle")
        svg.text(x + 776 / 12, 252, value, 16, STAT_COLORS[i], anchor="middle")

    if chart:
        svg.rect(404, 73, 22, 3, WARM, r=2)
        svg.text(432, 80, "TEMP °C", 12, WARM)
        svg.rect(524, 73, 22, 3, COOL, r=2)
        svg.text(552, 80, "RAIN mm", 12, COOL)

        plot_x, plot_y, plot_w, plot_h = 444, 88, 300, 78
        svg.text(436, 98, "26°", 10, WARM, anchor="end")
        svg.text(436, 163, "12°", 10, WARM, anchor="end")
        svg.text(750, 98, "2.0", 10, COOL)
        svg.text(750, 163, "0", 10, COOL)
        for i in range(3):
            y = plot_y + i * (plot_h / 2)
            svg.rect(plot_x, y, plot_w, 1, CARD_HI)

        temps = [20, 19, 18, 17, 16, 15, 15, 16, 18, 20, 22, 24,
                 25, 26, 25, 24, 22, 20, 18, 17, 16, 15, 14, 14]
        rain = [0, 0, 0, 0, 0, 0, 0, 0, .1, .2, .4, .6,
                .4, .2, .1, .3, .8, 1.4, 1.8, 1.3, .6, .2, 0, 0]
        temp_points = [(plot_x + i * plot_w / 23,
                        plot_y + (26 - value) * plot_h / 14) for i, value in enumerate(temps)]
        rain_points = [(plot_x + i * plot_w / 23,
                        plot_y + (2 - value) * plot_h / 2) for i, value in enumerate(rain)]
        svg.polyline(temp_points, WARM, width=3)
        svg.polyline(rain_points, COOL, width=3)
        for i, label in enumerate(("15:00", "21:00", "03:00", "09:00")):
            svg.text(plot_x + plot_w * i / 4, 192, label, 11, MUTED)
    else:
        for i, (time, icon_kind, value, precip) in enumerate(hourly):
            x = 404 + (i % 4) * 92
            y = 70 + (i // 4) * 68
            svg.text(x + 46, y + 10, time, 12, MUTED, anchor="middle")
            icon(svg, icon_kind, x + 34, y + 16, 24, i + 1)
            try:
                temp_value = int(value.rstrip("°"))
            except ValueError:
                temp_value = 18
            svg.text(x + 46, y + 64, value, 16, temperature_color(temp_value),
                     anchor="middle", weight="600")
            if precip:
                svg.text(x + 78, y + 64, precip, 11, CYAN, anchor="middle")


def forecast_cards(svg, days, index_offset=1):
    for i, (nm, dt, kind, hi, lo, pp, mark, hol) in enumerate(days):
        x = 12 + i * 112
        svg.rect(x, 286, 104, 182, CARD, r=14,
                 stroke=ACCENT if i == 0 else None)
        tint = condition_color(kind)
        svg.rect(x + 1, 287, 102, 180, tint, r=13, opacity="0.20")
        svg.rect(x, 286, 104, 4, mark or tint, r=2)
        svg.text(x + 52, 306, nm, 18, mark or (ACCENT if i == 0 else TEXT),
                 anchor="middle", weight="600")
        svg.text(x + 52, 324, dt, 12, MUTED, anchor="middle")
        icon(svg, kind, x + 30, 330, 44, i + index_offset)
        svg.text(x + 52, 390, hi, 20, temperature_color(int(hi.rstrip("°"))),
                 anchor="middle", weight="600")
        svg.text(x + 52, 412, lo, 16, MUTED, anchor="middle")
        if pp:
            svg.text(x + 52, 434, "● " + pp, 12, COOL, anchor="middle")
        if hol:
            svg.text(x + 52, 452, hol, 10, DAYOFF, anchor="middle")


def weather_screen(chart=False):
    svg = Svg(W, H)
    header(svg, "Bad Marienberg", "Rheinland-Pfalz, Germany",
           "14:32", "31.07.2026", "● Dm5al  -52 dBm")

    stats = [("FEELS LIKE", "20 °C"), ("HUMIDITY", "78 %"), ("WIND", "3.4 m/s"),
             ("PRESSURE", "1013 hPa"), ("PRECIPITATION", "0.4 mm"),
             ("SUNRISE / SUNSET", "05:48 / 21:16")]
    hourly = [("15:00", "cloud", "21°", ""), ("18:00", "rain", "19°", "60%"),
              ("21:00", "rain", "17°", "70%"), ("00:00", "moon", "15°", ""),
              ("03:00", "moon", "14°", ""), ("06:00", "partly", "15°", ""),
              ("09:00", "partly", "18°", ""), ("12:00", "cloud", "20°", "")]
    current_card(svg, "cloud", 21, "Overcast", stats, hourly, chart=chart)

    days = [
        ("Today", "31.07", "cloud", "22°", "14°", "40%", None, None),
        ("Sat", "01.08", "rain", "19°", "13°", "80%", WARM, None),
        ("Sun", "02.08", "drizzle", "20°", "12°", "60%", DAYOFF, None),
        ("Mon", "03.08", "partly", "23°", "13°", "20%", None, None),
        ("Tue", "04.08", "sun", "26°", "15°", "", None, None),
        ("Wed", "05.08", "sun", "27°", "16°", "", None, None),
        ("Thu", "06.08", "storm", "24°", "15°", "70%", None, None),
    ]
    forecast_cards(svg, days)
    return svg


def holiday_screen(chart=False):
    """Same layout with a holiday in view, which the live window did not have."""
    svg = Svg(W, H)
    header(svg, "Bad Marienberg", "Rheinland-Pfalz, Germany",
           "09:05", "02.06.2026", "● Dm5al  -49 dBm")

    stats = [("FEELS LIKE", "25 °C"), ("HUMIDITY", "54 %"), ("WIND", "2.1 m/s"),
             ("PRESSURE", "1018 hPa"), ("PRECIPITATION", "0.0 mm"),
             ("SUNRISE / SUNSET", "05:19 / 21:38")]
    hourly = [("10:00", "partly", "24°", ""), ("13:00", "sun", "25°", ""),
              ("16:00", "sun", "24°", ""), ("19:00", "partly", "21°", ""),
              ("22:00", "moon", "18°", ""), ("01:00", "moon", "16°", ""),
              ("04:00", "moon", "15°", ""), ("07:00", "partly", "17°", "")]
    current_card(svg, "partly", 24, "Partly cloudy", stats, hourly, chart=chart)

    days = [
        ("Today", "02.06", "partly", "24°", "13°", "", None, None),
        ("Wed", "03.06", "sun", "26°", "14°", "", None, None),
        ("Thu", "04.06", "sun", "27°", "15°", "", DAYOFF, "Fronleichnam"),
        ("Fri", "05.06", "partly", "25°", "14°", "20%", None, None),
        ("Sat", "06.06", "rain", "21°", "13°", "70%", WARM, None),
        ("Sun", "07.06", "drizzle", "20°", "12°", "50%", DAYOFF, None),
        ("Mon", "08.06", "cloud", "22°", "13°", "30%", None, None),
    ]
    forecast_cards(svg, days, 20)
    return svg


def wifi_screen():
    svg = Svg(W, H)
    svg.rect(40, 20, 150, 48, CARD_HI, r=10)
    svg.text(115, 50, "‹  Back", 18, TEXT, anchor="middle")
    svg.text(210, 46, "Choose a Wi-Fi network", 28, TEXT, weight="600")
    svg.rect(570, 20, 190, 48, CARD_HI, r=10)
    svg.text(665, 50, "↻  Rescan", 18, TEXT, anchor="middle")

    svg.rect(40, 84, 720, 330, CARD, r=14)
    nets = [("Dm5al", "-52 dBm", True), ("FRITZ!Box 7590", "-61 dBm", True),
            ("Vodafone-2C4A", "-70 dBm", True), ("Gaeste-WLAN", "-74 dBm", False),
            ("o2-WLAN-8823", "-81 dBm", True)]
    for i, (ssid, rssi, sec) in enumerate(nets):
        y = 96 + i * 62
        if i == 0:
            svg.rect(48, y, 704, 56, CARD_HI, r=8)
        svg.text(68, y + 36, "●", 18, ACCENT)
        svg.text(96, y + 36, ssid, 20, TEXT)
        svg.text(736, y + 34, ("⌨  " if sec else "") + rssi, 16, MUTED, anchor="end")
    svg.text(40, 444, "Tap a network to connect.", 18, MUTED)
    return svg


def settings_screen():
    svg = Svg(W, H)
    svg.rect(40, 20, 150, 48, CARD_HI, r=10)
    svg.text(115, 50, "‹  Back", 18, TEXT, anchor="middle")
    svg.text(210, 46, "Settings", 28, TEXT, weight="600")

    svg.rect(40, 90, 720, 156, CARD, r=14)
    svg.text(64, 116, "Language", 20, TEXT, weight="600")
    svg.text(64, 142, "Interface language", 14, MUTED)
    for i, (name, active) in enumerate([("English", True), ("Русский", False),
                                        ("Deutsch", False)]):
        x = 64 + i * 230
        svg.rect(x, 174, 210, 52, ACCENT if active else CARD_HI, r=10)
        svg.text(x + 105, 207, name, 20, BG if active else TEXT, anchor="middle")

    svg.rect(40, 266, 720, 150, CARD, r=14)
    svg.text(64, 292, "Wi-Fi", 20, TEXT, weight="600")
    svg.text(64, 318, "Choose or change the network", 14, MUTED)
    svg.rect(64, 348, 320, 52, ACCENT, r=10)
    svg.text(224, 381, "Choose a Wi-Fi network", 18, BG, anchor="middle")
    svg.text(432, 381, "●  Dm5al", 16, MUTED)
    return svg


def main():
    os.makedirs(OUT, exist_ok=True)
    for name, fn in (("weather-screen", weather_screen),
                     ("weather-chart", lambda: weather_screen(chart=True)),
                     ("weather-holiday", holiday_screen),
                     ("weather-holiday-chart", lambda: holiday_screen(chart=True)),
                     ("wifi-screen", wifi_screen),
                     ("settings-screen", settings_screen)):
        path = os.path.join(OUT, name + ".svg")
        with open(path, "w", encoding="utf-8") as f:
            f.write(fn().render())
        print("wrote", path, os.path.getsize(path), "bytes")


if __name__ == "__main__":
    main()
