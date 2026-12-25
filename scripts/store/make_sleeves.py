"""Draws the invented sleeves of the sample music as pictures of 800 x 800, with Chrome or Chromium."""
import math
import shutil
import subprocess
import tempfile
from pathlib import Path

SIDE = 800


def rep(n, draw):
    return "".join(draw(i) for i in range(n))


def polar(cx, cy, r, turn):
    return cx + r * math.cos(turn), cy + r * math.sin(turn)


def grad(name, *stops, turn=90):
    rad = math.radians(turn)
    x, y = math.cos(rad), math.sin(rad)
    parts = "".join(f'<stop offset="{at}" stop-color="{c}"/>' for at, c in stops)
    return (f'<linearGradient id="{name}" x1="{max(0, -x):.2f}" y1="{max(0, -y):.2f}" x2="{max(0, x):.2f}" '
            f'y2="{max(0, y):.2f}">{parts}</linearGradient>')


def glow(name, inner, outer):
    return (f'<radialGradient id="{name}"><stop offset="0" stop-color="{inner}"/>'
            f'<stop offset="1" stop-color="{outer}" stop-opacity="0"/></radialGradient>')


def full(fill):
    return f'<rect width="200" height="200" fill="{fill}"/>'


def words(x, y, size, text, fill, font="Noto Sans", weight=800, more=""):
    return (f'<text x="{x}" y="{y}" font-family="{font}" font-size="{size}" font-weight="{weight}" '
            f'fill="{fill}" {more}>{text}</text>')


def wave(y, a, fill, p=0):
    return (f'<path fill="{fill}" d="M0 {y} C 35 {y - a} 65 {y - a} 100 {y + p} S 165 {y + a} 200 {y} '
            f'V200 H0Z"/>')


def lantern_season():
    lights = rep(4, lambda i: f'<rect x="{112 + i * 6}" y="{128 + i * 14}" width="{40 - i * 12}" height="3" '
                              f'rx="1.5" fill="#F6B26B" opacity="{.8 - i * .15}"/>')
    return (grad("a", (0, "#0C3A47"), (.56, "#2B8590")) + full("url(#a)") + glow("b", "#FFE2AE", "#F6B26B")
            + '<circle cx="132" cy="78" r="66" fill="url(#b)" opacity=".7"/>'
            '<circle cx="132" cy="78" r="31" fill="#FBD9A0"/>' + wave(104, 10, "#2A8791") + wave(124, 9, "#1B6A78", 4)
            + wave(146, 11, "#124F5E", -3) + wave(170, 8, "#0A3440", 3)
            + '<path d="M52 112 l26 0 -5 9 -16 0Z M64 110 V84 l13 24Z" fill="#FCEFD8"/>' + lights)


def paper_suns():
    return (full("#F3D9B8") + '<circle cx="72" cy="86" r="56" fill="#E4472B"/>'
            '<circle cx="128" cy="86" r="56" fill="#F39A2D" style="mix-blend-mode:multiply"/>'
            '<circle cx="100" cy="132" r="56" fill="#D9376B" style="mix-blend-mode:multiply"/>')


def half_past_violet():
    fills = ["#3B1F78", "#54299A", "#7336B5", "#9A47C4", "#C45CC6", "#E97BB8", "#F9A9A6", "#FDDCB0"]
    return (full("#2A1654") + rep(8, lambda i: f'<circle cx="100" cy="200" r="{172 - i * 21}" fill="{fills[i]}"/>')
            + '<circle cx="152" cy="36" r="8" fill="#FDDCB0"/>')


def monsoon_radio():
    return (full("#0F4A37") + rep(16, lambda i: f'<path d="M{i * 18 - 60} 0 l70 200" stroke="#1F7355" stroke-width="3"/>')
            + '<path d="M100 178 C 30 150 34 66 100 24 C 166 66 170 150 100 178Z" fill="#B9D45C"/>'
            '<path d="M100 178 C 166 150 170 66 100 24Z" fill="#94B93F"/>'
            '<path d="M100 178 V40 M100 150 L64 118 M100 150 L136 118 M100 120 L62 88 M100 120 L138 88 M100 90 '
            'L74 66 M100 90 L126 66" stroke="#0F4A37" stroke-width="4" fill="none" stroke-linecap="round"/>')


def northbound():
    pines = rep(11, lambda i: f'<path d="M{i * 20 - 6} 200 l12 -{38 + (i * 37) % 24} 12 {38 + (i * 37) % 24}Z" '
                              'fill="#1B2050"/>')
    return (grad("a", (0, "#D9708F"), (.6, "#FBC7AE")) + full("url(#a)")
            + '<circle cx="60" cy="74" r="20" fill="#FFF0DA"/>'
            '<path d="M0 134 L46 78 L78 116 L124 54 L200 138 V200 H0Z" fill="#6C6BB0"/>'
            '<path d="M124 54 L104 81 L117 76 L126 86 L136 75 L146 78Z" fill="#FFF0DA"/>'
            '<path d="M0 158 L60 116 L112 160 L160 122 L200 152 V200 H0Z" fill="#3A3F86"/>' + pines)


def sugar_static():
    return (full("#FF6FA8") + rep(10, lambda i: f'<rect y="{i * 20}" width="200" height="{2 + i * 1.7}" fill="#FFD3E2"/>')
            + '<path d="M100 46 C 124 12 176 40 158 88 C 148 116 118 134 100 156 C 82 134 52 116 42 88 C 24 40 76 '
            '12 100 46Z" fill="#D41E68"/><path d="M58 84 h20 l8 -22 14 48 12 -34 8 8 h22" stroke="#FFF" '
            'stroke-width="6" fill="none" stroke-linejoin="round" stroke-linecap="round"/>')


def gold_teeth():
    return (full("#F2B90F") + '<path d="M0 0H100V100H0Z M100 100H200V200H100Z" fill="#1C1710"/>'
            '<circle cx="100" cy="100" r="62" fill="#F2B90F"/><path d="M100 38 A62 62 0 0 1 100 162Z" fill="#1C1710"/>'
            '<circle cx="100" cy="69" r="15" fill="#1C1710"/><circle cx="100" cy="131" r="15" fill="#F2B90F"/>')


def kite_weather():
    return (grad("a", (0, "#3E9FD0"), (1, "#B9E3F2")) + full("url(#a)")
            + '<path d="M0 150 q30 -34 64 -14 q18 -34 58 -20 q40 -20 78 24 V200 H0Z" fill="#EAF7FB"/>'
            '<path d="M118 28 L156 62 L124 112 L92 66Z" fill="#F4543C"/><path d="M118 28 L124 112 L92 66Z" fill="#FFC83D"/>'
            '<path d="M124 112 C 118 140 84 128 82 156 S 52 172 44 200" stroke="#1F4E79" stroke-width="3" fill="none"/>')


def red_line_home():
    stops = [(70, 60), (130, 120), (40, 40), (100, 150), (60, 160), (150, 40)]
    return (full("#B31B2C") + '<g fill="none" stroke-width="10" stroke-linecap="round" stroke-linejoin="round">'
            '<path d="M-10 60 H70 L130 120 H210" stroke="#FFF3E6"/><path d="M40 -10 V90 L100 150 V210" stroke="#F6B04A"/>'
            '<path d="M-10 160 H60 L150 70 V-10" stroke="#2A2140"/></g>'
            + "".join(f'<circle cx="{x}" cy="{y}" r="9" fill="#B31B2C" stroke="#FFF3E6" stroke-width="4"/>' for x, y in stops))


def stillwater():
    return (grad("a", (0, "#F0F3F5"), (1, "#C2CDD6")) + full("url(#a)")
            + rep(9, lambda i: f'<ellipse cx="100" cy="118" rx="{12 + i * 13}" ry="{3 + i * 5.4}" fill="none" '
                               f'stroke="#45566B" stroke-width="{2.6 - i * .22}"/>')
            + '<path d="M100 26 C 90 48 86 54 86 64 a14 14 0 0 0 28 0 C 114 54 110 48 100 26Z" fill="#45566B"/>')


def after_the_fair():
    turns = [i * math.pi / 4 for i in range(8)]
    lamps = ["#F2617A", "#6FD0C6", "#F7C86A", "#A98BF0"]
    spokes = "".join('<path d="M100 88 L{:.1f} {:.1f}"/>'.format(*polar(100, 88, 58, t)) for t in turns)
    lights = "".join('<circle cx="{0:.1f}" cy="{1:.1f}" r="15" fill="{2}" opacity=".25"/><circle cx="{0:.1f}" '
                     'cy="{1:.1f}" r="8" fill="{2}"/>'.format(*polar(100, 88, 58, t), lamps[i % 4])
                     for i, t in enumerate(turns))
    return (grad("a", (0, "#24103A"), (.75, "#5A2A72")) + full("url(#a)") + '<rect y="150" width="200" height="50" fill="#1D0E30"/>'
            + rep(26, lambda i: f'<circle cx="{(i * 67) % 200}" cy="{(i * 41) % 140}" r="{.5 + i % 3 * .3}" fill="#FFE9C4" opacity=".7"/>')
            + '<g stroke="#F7C86A" stroke-width="3" fill="none"><circle cx="100" cy="88" r="58"/>'
            f'<circle cx="100" cy="88" r="44"/>{spokes}<path d="M100 88 L70 168 M100 88 L130 168" stroke-width="5"/></g>' + lights)


def fernlight():
    def frond(k):
        x, h = 24 + k * 38, 120 + (k * 53) % 50
        fill = "#4C7A2C" if k % 2 else "#6E9E3A"
        def pair(i):
            y, rx = 196 - h + 14 + i * h / 10, 5 + i * .9
            at = f"{x} {y}"
            return (f'<ellipse cx="{x - 9 + i * .4}" cy="{y}" rx="{rx}" ry="3.6" transform="rotate(28 {at})" fill="{fill}"/>'
                    f'<ellipse cx="{x + 9 - i * .4}" cy="{y}" rx="{rx}" ry="3.6" transform="rotate(-28 {at})" fill="{fill}"/>')
        return f'<path d="M{x} 200 V{200 - h}" stroke="#33561F" stroke-width="3"/>' + rep(9, pair)
    return grad("a", (0, "#F6F0CC"), (1, "#D5D191")) + full("url(#a)") + rep(5, frond)


def glass_harbour():
    colours = ["#FFD9A0", "#FF9E7A", "#F26B8A", "#B6509E", "#6C48A8"]
    def light(i):
        x, h = 8 + i * 13.6, [34, 58, 41, 70, 29, 62, 48, 80, 37, 54, 26, 66, 44, 31][i]
        c = colours[(i * 3) % 5]
        return (f'<rect x="{x}" y="{104 - h}" width="9" height="{h}" fill="#1A1440"/>'
                f'<rect x="{x}" y="106" width="9" height="{h * 1.5}" fill="{c}" opacity=".6"/>'
                f'<rect x="{x + 2}" y="{110 - h}" width="2" height="2" fill="{c}"/><rect x="{x + 5}" y="{118 - h}" width="2" height="2" fill="{c}"/>')
    return (grad("a", (0, "#2C1E66"), (.55, "#F58A6B"), (.56, "#3A2470"), (1, "#120C33")) + full("url(#a)") + rep(14, light)
            + rep(12, lambda i: f'<rect x="0" y="{112 + i * 8}" width="200" height="{1 + i * .25}" fill="#1B1245" opacity=".75"/>'))


def slow_orbit():
    stars = rep(50, lambda i: f'<circle cx="{(i * 73) % 200}" cy="{(i * 131) % 200}" r="{.4 + i % 4 * .25}" fill="#FFF" opacity=".75"/>')
    return (full("#0B1230") + stars + grad("a", (0, "#FFB25E"), (.6, "#E2543F"), (1, "#5C1D4E"), turn=60)
            + '<g transform="rotate(-18 100 104)"><path d="M12 104 a88 22 0 0 1 176 0" fill="none" stroke="#F3D7B0" stroke-width="5"/>'
            '<circle cx="100" cy="104" r="52" fill="url(#a)"/><path d="M52 92 q48 14 96 -4 M49 110 q50 16 102 -2" stroke="#FFD9A0" '
            'stroke-width="3" fill="none" opacity=".45"/><path d="M12 104 a88 22 0 0 0 176 0" fill="none" stroke="#F3D7B0" stroke-width="5"/>'
            '<path d="M22 104 a78 17 0 0 0 156 0" fill="none" stroke="#C98B6B" stroke-width="2"/></g>'
            '<circle cx="164" cy="36" r="7" fill="#C9D3F2"/>')


def velvet_static():
    lit = {1, 6, 8, 13, 15, 18, 23, 26, 28, 31}
    panes = rep(36, lambda i: f'<rect x="{26 + i % 6 * 26}" y="{18 + i // 6 * 30}" width="18" height="22" rx="1" '
                              f'fill="{"#FFC65C" if i in lit else "#143B4C"}" opacity="{1 if i in lit else .8}"/>')
    rain = rep(46, lambda i: f'<path d="M{(i * 59) % 210} {(i * 37) % 200} l-5 16" stroke="#8FE3E8" stroke-width="1" opacity=".55"/>')
    return full("#0A2230") + panes + rain


def marigold():
    fills = ["#E4571E", "#F27A1D", "#F99B25", "#FFBE3D", "#FFDA6E"]
    def ring(k):
        n, r = 16 - k * 2, 74 - k * 15
        return rep(n, lambda i: '<ellipse cx="100" cy="{0}" rx="{1}" ry="{2}" fill="{3}" stroke="#B93C12" stroke-width=".6" '
                                'transform="rotate({4:.1f} 100 100)"/>'.format(100 - r * .72, 15 - k * 1.8, r * .42, fills[k], (i + k * .5) * 360 / n))
    return full("#0F5C5A") + rep(5, ring) + '<circle cx="100" cy="100" r="9" fill="#8A2B0C"/>'


def cassette_summer():
    bands = ["#F9D9A6", "#F4A259", "#E8633A", "#B8314A", "#5B2A55"]
    return (full("#F6E7C8") + '<clipPath id="c"><circle cx="100" cy="82" r="50"/></clipPath>'
            '<g clip-path="url(#c)">' + rep(5, lambda i: f'<rect x="40" y="{32 + i * 20}" width="120" height="20" fill="{bands[i]}"/>') + "</g>"
            + rep(5, lambda i: f'<path d="M0 {146 + i * 11} H200" stroke="{bands[i]}" stroke-width="7"/>')
            + '<path d="M150 136 q-6 -40 -2 -66" stroke="#2F1B3A" stroke-width="4" fill="none"/>'
            + rep(6, lambda i: f'<path d="M148 70 q18 -14 34 4 q-18 -4 -34 -4Z" fill="#2F1B3A" transform="rotate({i * 58 - 150} 148 70)"/>'))


def blue_hour():
    posts = rep(5, lambda i: f'<path d="M{118 + i * i * 5 + i * 3} {112 + i * 5} v-{8 + i * 13}" stroke="#0A1230" stroke-width="{1 + i * .7}"/>'
                             f'<circle cx="{118 + i * i * 5 + i * 3}" cy="{104 - i * 8}" r="{4 + i * 3}" fill="#FFD98A" opacity=".3"/>'
                             f'<circle cx="{118 + i * i * 5 + i * 3}" cy="{104 - i * 8}" r="{1.4 + i * .7}" fill="#FFF0C9"/>')
    return (grad("a", (0, "#0D1B52"), (.5, "#3F63C9"), (.58, "#F2A7B5")) + full("url(#a)")
            + '<path d="M0 112 L36 100 L70 110 L112 96 L150 109 L200 98 V200 H0Z" fill="#15235C"/>'
            '<path d="M96 112 h8 L176 200 H24Z" fill="#0A1230"/><path d="M99.4 114 h1.2 l2 14 h-5Z M97 136 h6 l4 24 h-14Z M91.5 170 h17 l5 30 '
            'h-27Z" fill="#FFE2A8"/>' + posts)


def cinder_and_snow():
    def tree(x, y, size, turn, depth):
        x2, y2 = polar(x, y, size, turn)
        line = f'<path d="M{x:.1f} {y:.1f} L{x2:.1f} {y2:.1f}" stroke-width="{depth * 1.1:.1f}"/>'
        if depth <= 1:
            return line
        return line + tree(x2, y2, size * .74, turn - .42, depth - 1) + tree(x2, y2, size * .7, turn + .5, depth - 1)
    snow = rep(60, lambda i: f'<circle cx="{(i * 83) % 200}" cy="{(i * 57) % 176}" r="{.8 + i % 3 * .6}" fill="#FFF" opacity=".85"/>')
    return (grad("a", (0, "#B9281F"), (.85, "#F0894F")) + full("url(#a)") + '<circle cx="138" cy="70" r="30" fill="#FBE3C8"/>'
            f'<g stroke="#1F1418" stroke-linecap="round" fill="none">{tree(84, 176, 44, -math.pi / 2, 7)}</g>'
            '<path d="M0 172 q60 -14 110 0 t90 -4 V200 H0Z" fill="#FFF6EE"/>' + snow)


def daydream_engine():
    tops = ["#FFD166", "#EF476F", "#06D6A0", "#8E7CFF", "#5BC8F5"]
    def block(n):
        i, j = n % 5, n // 5
        x, y = 100 + (i - j) * 22, 52 + (i + j) * 12.5
        h = 8 + (i * 7 + j * 11) % 26
        y -= h - 8
        top = tops[(i * 2 + j) % 5]
        return (f'<path d="M{x} {y} l20 11.5 -20 11.5 -20 -11.5Z" fill="{top}"/><path d="M{x - 20} {y + 11.5} l20 11.5 v{h + 10} l-20 -11.5Z" fill="{top}"/>'
                f'<path d="M{x - 20} {y + 11.5} l20 11.5 v{h + 10} l-20 -11.5Z" fill="#1B1140" opacity=".35"/>'
                f'<path d="M{x + 20} {y + 11.5} l-20 11.5 v{h + 10} l20 -11.5Z" fill="{top}"/><path d="M{x + 20} {y + 11.5} l-20 11.5 v{h + 10} l20 -11.5Z" fill="#1B1140" opacity=".6"/>')
    return full("#251A5A") + rep(25, block)


def rosewater():
    blobs = [("#FF8FA3", 40, 50, 78), ("#FFC9B5", 150, 40, 70), ("#C2185B", 160, 150, 84), ("#FF5C8A", 60, 160, 72), ("#FFE6DC", 100, 96, 46)]
    return (full("#F48AA5") + '<filter id="f" x="-50%" y="-50%" width="200%" height="200%"><feGaussianBlur stdDeviation="16"/></filter>'
            '<g filter="url(#f)">' + "".join(f'<circle cx="{x}" cy="{y}" r="{r}" fill="{c}"/>' for c, x, y, r in blobs) + "</g>"
            + words(16, 180, 20, "Rosewater", "#FFF8F4", "Noto Serif", 500, 'font-style="italic"'))


def copper_sky():
    return (grad("a", (0, "#7A2E1D"), (.6, "#F0A04B")) + full("url(#a)") + '<circle cx="146" cy="64" r="22" fill="#FFE7BD"/>'
            '<path d="M0 118 Q60 78 120 116 T200 104 V200 H0Z" fill="#C9602C"/><path d="M0 118 Q60 78 120 116 Q70 112 40 150 Q20 170 0 172Z" fill="#E98A45"/>'
            '<path d="M0 160 Q70 112 200 158 V200 H0Z" fill="#8A3418"/><path d="M74 136 Q130 136 200 158 V200 H120 Q130 160 74 136Z" fill="#5A1E12"/>')


def paper_moth():
    wing = ('<path d="M100 96 C 124 40 182 34 188 58 C 192 92 142 112 100 108Z" fill="#E9D8B4"/><path d="M100 108 C 138 112 168 134 154 158 C 136 '
            '172 108 142 100 116Z" fill="#CBA876"/><circle cx="152" cy="74" r="11" fill="#6B2F3A"/><circle cx="152" cy="74" r="5" fill="#F3C969"/>'
            '<circle cx="134" cy="138" r="6" fill="#6B2F3A"/><path d="M110 98 Q140 66 180 56 M110 104 Q146 96 178 80" stroke="#8E6B45" stroke-width="1.6" fill="none"/>')
    return (full("#1D2B2A") + rep(10, lambda i: f'<circle cx="100" cy="100" r="{12 + i * 13}" fill="none" stroke="#35504C" stroke-width="1"/>')
            + f'<g>{wing}</g><g transform="matrix(-1 0 0 1 200 0)">{wing}</g><ellipse cx="100" cy="108" rx="7" ry="28" fill="#4A2A2A"/>'
            '<path d="M98 82 Q90 62 78 58 M102 82 Q110 62 122 58" stroke="#E9D8B4" stroke-width="2" fill="none"/>')


def two_left_shoes():
    return (full("#1F4BFF") + words(10, 74, 72, "TWO", "#FFE14A", weight=900, more='textLength="180" lengthAdjust="spacingAndGlyphs"')
            + words(10, 132, 72, "LEFT", "#FFF", weight=900, more='textLength="180" lengthAdjust="spacingAndGlyphs"')
            + words(10, 190, 72, "SHOES", "#FF5A3C", weight=900, more='textLength="180" lengthAdjust="spacingAndGlyphs"'))


SLEEVES = [lantern_season, paper_suns, half_past_violet, monsoon_radio, northbound, sugar_static, gold_teeth, kite_weather,
           red_line_home, stillwater, after_the_fair, fernlight, glass_harbour, slow_orbit, velvet_static, marigold,
           cassette_summer, blue_hour, cinder_and_snow, daydream_engine, rosewater, copper_sky, paper_moth, two_left_shoes]

# The grain and the soft edge of a printed sleeve.
PRINT = ('<filter id="grain"><feTurbulence type="fractalNoise" baseFrequency=".9" numOctaves="2" seed="7"/>'
         '<feColorMatrix values="0 0 0 0 .5  0 0 0 0 .5  0 0 0 0 .5  0 0 0 1.4 -.35"/></filter>'
         '<rect width="200" height="200" filter="url(#grain)" opacity=".16" style="mix-blend-mode:overlay"/>')


def draw(folder):
    """One picture per sleeve, named by its number; those that are there stay."""
    folder = Path(folder)
    folder.mkdir(parents=True, exist_ok=True)
    if len(list(folder.glob("*.jpg"))) == len(SLEEVES):
        return
    from PIL import Image

    chrome = next(filter(None, map(shutil.which, ("google-chrome-stable", "google-chrome", "chromium"))), None)
    if chrome is None:
        raise SystemExit("Chrome or Chromium is needed for the sleeves")
    with tempfile.TemporaryDirectory() as work:
        # Pages of their own, so the names of the colours do not meet.
        frames = "".join(f'<iframe src="{i}.svg" style="left:{i % 6 * SIDE}px;top:{i // 6 * SIDE}px"></iframe>' for i in range(len(SLEEVES)))
        for i, sleeve in enumerate(SLEEVES):
            Path(work, f"{i}.svg").write_text(f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 200 200" width="{SIDE}" height="{SIDE}">{sleeve()}{PRINT}</svg>')
        Path(work, "all.html").write_text(f"<style>body{{margin:0}}iframe{{position:absolute;border:0;width:{SIDE}px;height:{SIDE}px}}</style>{frames}")
        subprocess.run([chrome, "--headless=new", "--disable-gpu", "--hide-scrollbars", "--allow-file-access-from-files", f"--user-data-dir={work}/profile",
                        f"--window-size={6 * SIDE},{4 * SIDE}", f"--screenshot={work}/all.png", f"file://{work}/all.html"],
                       check=True, capture_output=True, timeout=120)
        sheet = Image.open(Path(work, "all.png")).convert("RGB")
        for i in range(len(SLEEVES)):
            x, y = i % 6 * SIDE, i // 6 * SIDE
            sheet.crop((x, y, x + SIDE, y + SIDE)).save(folder / f"{i}.jpg", quality=93)


if __name__ == "__main__":
    import sys
    draw(sys.argv[1])
