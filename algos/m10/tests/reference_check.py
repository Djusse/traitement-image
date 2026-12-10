#!/usr/bin/env python3
"""Vérification croisée du lot M10 par une implémentation Python indépendante.

Outil de développement (cahier des charges §14 : prototyper en Python est permis
pour vérifier une formule, jamais pour la livraison). Il recalcule chaque
algorithme avec un code différent du C (autre formulation quand c'est possible)
et compare octet à octet avec les sorties de bin/traitimg-m10.

    python3 tests/reference_check.py
"""
import json, math, pathlib, subprocess, sys, tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent
BIN = ROOT / "bin" / "traitimg-m10"
GRAY = ROOT / "tests/images/test_gray_256.pgm"
COLOR = ROOT / "tests/images/test_color_128.ppm"


def read_pnm(path):
    data = pathlib.Path(path).read_bytes()
    tok, i = [], 0
    while len(tok) < 4:
        while data[i:i+1].isspace():
            i += 1
        j = i
        while not data[j:j+1].isspace():
            j += 1
        tok.append(data[i:j].decode()); i = j
    i += 1
    magic, w, h = tok[0], int(tok[1]), int(tok[2])
    c = 1 if magic == "P5" else 3
    return w, h, c, list(data[i:i + w * h * c])


def to_gray(w, h, c, px):
    if c == 1:
        return px
    return [int(0.299 * px[3*i] + 0.587 * px[3*i+1] + 0.114 * px[3*i+2] + 0.5) for i in range(w * h)]


def run(algo, image, **params):
    out = pathlib.Path(tempfile.mkdtemp())
    cmd = [str(BIN), algo, "--in", str(image), "--out", str(out)]
    for k, v in params.items():
        cmd += ["--param", f"{k}={v}"]
    r = subprocess.run(cmd, capture_output=True, text=True)
    assert r.returncode == 0, (algo, r.stderr)
    return out


def check(name, ok):
    print(("  OK   " if ok else "  FAIL ") + name)
    return ok


def main():
    results = []
    w, h, c, px = read_pnm(GRAY)
    g = to_gray(w, h, c, px)
    n = len(g)

    # threshold
    out = run("threshold", GRAY, threshold=100)
    _, _, _, r = read_pnm(out / "result.pgm")
    results.append(check("threshold", r == [255 if v >= 100 else 0 for v in g]))

    # threshold_multi
    out = run("threshold_multi", GRAY, thresholds="60,100,160")
    _, _, _, r = read_pnm(out / "result.pgm")
    exp = [round(sum(v >= t for t in (60, 100, 160)) * 255 / 3 + 1e-9) for v in g]
    results.append(check("threshold_multi", r == exp))

    # otsu : maximisation de la variance inter-classes (formulation duale)
    hist = [0] * 256
    for v in g: hist[v] += 1
    mu = sum(g) / n
    best, bt = -1, 0
    for t in range(1, 256):
        n1 = sum(hist[:t]); n2 = n - n1
        if n1 == 0 or n2 == 0: continue
        m1 = sum(i * hist[i] for i in range(t)) / n1
        m2 = sum(i * hist[i] for i in range(t, 256)) / n2
        sb = (n1 / n) * (n2 / n) * (m1 - m2) ** 2
        if sb > best + 1e-9: best, bt = sb, t
    out = run("otsu", GRAY)
    j = json.load(open(out / "threshold.json"))
    _, _, _, r = read_pnm(out / "result.pgm")
    var_tot = sum((v - mu) ** 2 for v in g) / n
    results.append(check(f"otsu T={j['threshold']} (ref {bt})", j["threshold"] == bt and r == [255 if v >= bt else 0 for v in g]))
    results.append(check("otsu sigma_within = var_totale - var_inter",
                         abs(j["sigma_within"] - (var_tot - best)) < 1e-3))

    # isodata
    T = mu
    for it in range(100):
        a = [v for v in g if v < T]; b = [v for v in g if v >= T]
        if not a or not b: break
        Tn = (sum(a) / len(a) + sum(b) / len(b)) / 2
        d = abs(Tn - T); T = Tn
        if d < 1: break
    out = run("isodata", GRAY)
    j = json.load(open(out / "threshold.json"))
    results.append(check(f"isodata T={j['threshold']} (ref {int(T + .5)})", j["threshold"] == int(T + .5)))

    # threshold_optimal : T minimise bien P(err) pour les paramètres rapportés
    out = run("threshold_optimal", GRAY)
    j = json.load(open(out / "threshold.json"))
    b, o = j["background"], j["object"]
    phi = lambda z: 0.5 * math.erfc(-z / math.sqrt(2))
    err = lambda t: b["weight"] * (1 - phi((t - .5 - b["mean"]) / b["sigma"])) + o["weight"] * phi((t - .5 - o["mean"]) / o["sigma"])
    bt = min(range(1, 256), key=lambda t: (round(err(t), 12), t))
    results.append(check(f"threshold_optimal T={j['threshold']} (ref {bt})", abs(err(j['threshold']) - err(bt)) < 1e-9))

    # threshold_adaptive : fenêtre brute, bordure replicate
    def adaptive(method, win, offset=10.0, k=-0.2, t=0.15):
        r_ = win // 2
        res = []
        for y in range(h):
            for x in range(w):
                s = s2 = 0
                for dy in range(-r_, r_ + 1):
                    yy = min(max(y + dy, 0), h - 1)
                    for dx in range(-r_, r_ + 1):
                        v = g[yy * w + min(max(x + dx, 0), w - 1)]
                        s += v; s2 += v * v
                m = s / (win * win)
                if method == "mean": T_ = m + offset
                elif method == "bradley": T_ = m * (1 - t)
                else: T_ = m + k * math.sqrt(max(0, (s2 - s * s / (win * win)) / (win * win)))
                res.append(255 if g[y * w + x] >= T_ else 0)
        return res
    for method, win, kw in (("mean", 15, {}), ("bradley", 11, {"t": 0.2}), ("niblack", 9, {"k": -0.3})):
        out = run("threshold_adaptive", GRAY, method=method, window=win, **kw)
        _, _, _, r = read_pnm(out / "result.pgm")
        results.append(check(f"threshold_adaptive {method} w={win}", r == adaptive(method, win, **kw)))

    # kmeans : réimplémentation complète (k-means++, xorshift32, Lloyd)
    def kmeans(data, d, k, seed=1234, max_iter=100):
        npts = len(data) // d
        s = seed or 1234
        def nxt():
            nonlocal s
            x = s; x ^= (x << 13) & 0xFFFFFFFF; x ^= x >> 17; x ^= (x << 5) & 0xFFFFFFFF
            s = x; return x
        rd = lambda: nxt() / 4294967296.0
        pt = lambda i: data[i*d:(i+1)*d]
        d2 = lambda p, c: sum((a - b) ** 2 for a, b in zip(p, c))
        idx = min(int(rd() * npts), npts - 1)
        cen = [list(map(float, pt(idx)))]
        D = [d2(pt(i), cen[0]) for i in range(npts)]
        for _ in range(1, k):
            tot = sum(D); target = rd() * tot; cum = 0; pick = None; last = 0
            for i in range(npts):
                if D[i] > 0: last = i
                cum += D[i]
                if cum > target and D[i] > 0: pick = i; break
            if pick is None: pick = last
            cen.append(list(map(float, pt(pick))))
            D = [min(D[i], d2(pt(i), cen[-1])) for i in range(npts)]
        lab = [-1] * npts
        for it in range(max_iter):
            changed = False
            for i in range(npts):
                p = pt(i); best = min(range(k), key=lambda c: (d2(p, cen[c]), c))
                if lab[i] != best: lab[i] = best; changed = True
            if not changed: break
            for cl in range(k):
                m = [i for i in range(npts) if lab[i] == cl]
                if m: cen[cl] = [sum(data[i*d+j] for i in m) / len(m) for j in range(d)]
        return cen, lab

    cen, lab = kmeans(g, 1, 4, seed=7)
    out = run("kmeans", GRAY, k=4, seed=7)
    _, _, _, r = read_pnm(out / "result.pgm")
    exp = [int(cen[l][0] + 0.5) for l in lab]
    j = json.load(open(out / "centers.json"))
    results.append(check("kmeans gray k=4 seed=7 (image)", r == exp))
    results.append(check("kmeans gray centres", all(abs(a[0] - b[0]) < 0.006 for a, b in zip(j["centers"], cen))))

    cw, ch, cc, cpx = read_pnm(COLOR)
    cen, lab = kmeans(cpx, 3, 4)
    out = run("kmeans", COLOR, k=4, space="rgb")
    _, _, _, r = read_pnm(out / "result.ppm")
    exp = [int(cen[l][j] + 0.5) for l in lab for j in range(3)]
    results.append(check("kmeans rgb k=4 (image .ppm)", r == exp))

    print(f"\n{sum(results)}/{len(results)} verifications reussies")
    return 0 if all(results) else 1


if __name__ == "__main__":
    sys.exit(main())
