"""The original game's data, read from tools/original: its symbols as rows of 0-3, its ground and its targets."""
import re
from pathlib import Path

SRC = Path(__file__).resolve().parent / "original"
CHARS = " *-#"                # 0 clear, 1 the plane's own colour, 2 its other one, 3 white


def _arrays():
    text = (SRC / "swsymbol.c").read_text()
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    text = re.sub(r"^\s*//.*$", "", text, flags=re.M)
    out = {}
    # A lone symbol, then the lists, which may name lone ones
    for m in re.finditer(r"static const char (\w+)\[\] =(.*?);", text, re.S):
        out[m[1]] = ["".join(re.findall(r'"(.*?)"', m[2]))]
    for m in re.finditer(r"static const char \*(\w+)\[\] = \{(.*?)\};", text, re.S):
        syms = []
        for part in m[2].split(","):
            part = re.sub(r"//.*", "", part).strip()
            if part.startswith('"'):
                syms.append("".join(re.findall(r'"(.*?)"', part)))
            elif part:
                syms += out[part]
        out[m[1]] = syms
    return {k: [_rows(s) for s in v] for k, v in out.items()}


def _rows(s):
    lines = [l for l in s.split("\\n") if l]
    w = max((len(l) + 1) // 2 for l in lines)
    return [[max(0, CHARS.find(l[x * 2])) if x * 2 < len(l) else 0 for x in range(w)] for l in lines]


def turn(sym, quarters, mirror=False):
    """As swsymbol.c's Rotate(): quarter turns to the left, then upside down"""
    for _ in range(quarters):
        h, w = len(sym), len(sym[0])
        out = [[0] * h for _ in range(w)]
        for y in range(h):
            for x in range(w):
                out[w - 1 - x][y] = sym[y][x]
        sym = out
    return sym[::-1] if mirror else sym


def hmirror(sym):
    return [r[::-1] for r in sym]


SYMS = _arrays()


def plane(angle, orient):
    """symbol_plane, as movepln() picks it"""
    a = (16 - angle) % 16 if orient else angle
    return turn(SYMS["swplnsym"][a % 4], a // 4, bool(orient))


def ground():
    text = (SRC / "swgames.c").read_text()
    body = re.search(r"original_ground\[\] =\s*\{(.*?)\};", text, re.S)[1]
    return [int(n) for n in re.findall(r"\d+", re.sub(r"/\*.*?\*/|//.*", "", body, flags=re.S if False else 0))]


def objects():
    """[(type, x, orient, left, right, faction, transform)]"""
    text = (SRC / "swgames.c").read_text()
    body = re.search(r"original_targets\[\] = \{(.*?)\n\};", text, re.S)[1]
    out = []
    for m in re.finditer(r"\{(\w+), (\d+), (\d+), (\d+), (\d+), FACTION_(\w+)(?:, TRANSFORM_(\w+))?\}", body):
        out.append((m[1], int(m[2]), int(m[3]), int(m[4]), int(m[5]), m[6], m[7] or "NONE"))
    return out
