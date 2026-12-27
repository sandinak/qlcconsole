#!/usr/bin/env python3
"""Make resources/colorfilters/gels.json, the gel swatch books behind
Colour ▸ Gel or Kelvin (GelLibrary).

The source is the MIT-licensed `lighting_filters` dataset by Reid
Sox-Harris (https://github.com/eosti/color-filter-sds, on PyPI as
lighting_filters): each filter's CIE 1931 x, y and transmission Y as
measured under illuminant A (a tungsten lamp). A gel is the colour it
makes of a tungsten lamp, so that is what a match aims for.

    pip download --no-deps lighting_filters==0.1.1 -d /tmp/lf
    unzip /tmp/lf/lighting_filters-*.whl -d /tmp/lf/x
    python3 tools/gels/make-gels.py /tmp/lf/x/dataset/filters.json

Kept: Lee (L), Roscolux, Cinegel and Roscolene (R), GamColor (G) and
e-colour+ (E); dichroics and camera filters are left out. Entries with no
illuminant-A measurement are left out too.
"""
import json
import sys

KEEP = {"Lee", "Roscolux", "Cinegel", "Roscolene", "GamColor", "e-colour+"}
BRAND = {"Lee": "Lee", "Roscolux": "Rosco", "Cinegel": "Rosco", "Roscolene": "Rosco",
         "GamColor": "GAM", "e-colour+": "Rosco E-Colour+"}


def main(path, out="resources/colorfilters/gels.json"):
    data = json.load(open(path, encoding="utf-8"))["filters"]
    gels = []
    for code, f in data.items():
        a = f.get("src_a")
        if f.get("brand") not in KEEP or not a or not a.get("x") or not a.get("y"):
            continue
        x, y = float(a["x"]), float(a["y"])
        if not (0.0 < x < 0.8 and 0.0 < y < 0.9):
            continue
        gels.append({"c": code, "b": BRAND[f["brand"]], "n": f["name"].strip(),
                     "x": round(x, 4), "y": round(y, 4),
                     "t": round(float(a.get("Y") or 0.0), 2)})
    gels.sort(key=lambda g: (g["c"][0], int("".join(ch for ch in g["c"] if ch.isdigit()) or 0), g["c"]))
    doc = {"source": "lighting_filters 0.1.1 (MIT, Reid Sox-Harris), "
                     "https://github.com/eosti/color-filter-sds; x, y, transmission under illuminant A",
           "gels": gels}
    with open(out, "w", encoding="utf-8") as fh:
        json.dump(doc, fh, ensure_ascii=False, separators=(",", ":"))
        fh.write("\n")
    print(f"{len(gels)} gels -> {out}")


if __name__ == "__main__":
    main(*sys.argv[1:])
