# Versão orgânica: contorno de pena (grosso-fino, afinando onde a pena levanta) e borda de nanquim irregular
import math, random
import cairocffi as cairo

def noise1(rnd, n=6):
    """ruído periódico suave em [0,2π): soma de senos com fases sorteadas"""
    comps = [(k, rnd.uniform(0, 6.28), rnd.uniform(0.4, 1.0) / k) for k in range(1, n + 1)]
    tot = sum(a for _, _, a in comps)
    return lambda t: sum(a * math.sin(k * t + ph) for k, ph, a in comps) / tot

def normals(pts):
    n = len(pts); out = []
    # orientação: garante normal para fora
    area = sum(pts[i][0]*pts[(i+1)%n][1] - pts[(i+1)%n][0]*pts[i][1] for i in range(n))
    sgn = 1 if area > 0 else -1
    for i in range(n):
        a, b = pts[i-1], pts[(i+1) % n]
        dx, dy = b[0]-a[0], b[1]-a[1]; L = math.hypot(dx, dy) or 1
        out.append((sgn*dy/L, -sgn*dx/L))
    return out

def resample(pts, step):
    out = []; n = len(pts)
    for i in range(n):
        a, b = pts[i], pts[(i+1) % n]
        L = math.hypot(b[0]-a[0], b[1]-a[1]); k = max(1, int(L/step))
        for j in range(k): out.append((a[0]+(b[0]-a[0])*j/k, a[1]+(b[1]-a[1])*j/k))
    return out

def rough(pts, rnd, amp, freq=40):
    """borda de nanquim: desloca o contorno com ruído fino (sem desfoque)"""
    nz = noise1(rnd, 10); nrm = normals(pts); n = len(pts)
    return [(p[0] + nr[0]*amp*nz(2*math.pi*i/n*freq/10), p[1] + nr[1]*amp*nz(2*math.pi*i/n*freq/10)) for i, (p, nr) in enumerate(zip(pts, nrm))]

def poly(c, pts):
    c.move_to(*pts[0]); [c.line_to(*p) for p in pts[1:]]; c.close_path()

def ink_outline(c, pts, rnd, base_w, fill_white=True, light=None, gaps=True):
    """contorno de pena: largura varia ao longo da forma (mais grossa no lado da sombra),
    afina até quase sumir em 0-2 pontos onde a pena 'levanta'"""
    pts = resample(pts, 1.5); n = len(pts); nrm = normals(pts)
    if light is None: light = rnd.uniform(0, 6.28)
    cx = sum(p[0] for p in pts)/n; cy = sum(p[1] for p in pts)/n
    wob = noise1(rnd, 4)
    lifts = [rnd.uniform(0, 1) for _ in range(rnd.choice([0, 1, 1, 2]))] if gaps else []
    ws = []
    for i, p in enumerate(pts):
        ang = math.atan2(p[1]-cy, p[0]-cx); t = i / n
        side = 0.5 + 0.5*math.cos(ang - light)            # 1 no lado da sombra
        w = base_w * (0.30 + 0.95*side**1.4) * (1 + 0.22*wob(2*math.pi*t))
        for l in lifts:
            d = min(abs(t - l), 1 - abs(t - l))
            if d < 0.06: w *= 0.35 + 0.65*(d/0.06)**1.4
        ws.append(max(0.5, w))
    outer = [(p[0]+nr[0]*w*0.5, p[1]+nr[1]*w*0.5) for p, nr, w in zip(pts, nrm, ws)]
    inner = [(p[0]-nr[0]*w*0.5, p[1]-nr[1]*w*0.5) for p, nr, w in zip(pts, nrm, ws)]
    outer = rough(outer, rnd, base_w*0.10); inner = rough(inner, rnd, base_w*0.06)
    if fill_white:
        c.set_source_rgb(1, 1, 253/255); poly(c, inner); c.fill()
    c.set_source_rgb(0, 0, 0); c.set_fill_rule(cairo.FILL_RULE_EVEN_ODD)
    poly(c, outer); poly(c, inner); c.fill(); c.set_fill_rule(cairo.FILL_RULE_WINDING)
    return light

def ink_solid(c, pts, rnd, amp):
    pts = rough(resample(pts, 1.5), rnd, amp)
    c.set_source_rgb(0, 0, 0); poly(c, pts); c.fill()

def crescent(c, cx, cy, r, a0, span, w):
    """brilho curvo dentro da gota, afinando nas pontas"""
    N = 30; top = []; bot = []
    for i in range(N + 1):
        t = i/N; a = a0 + span*t; ww = w*math.sin(math.pi*t)**0.8 + 0.3
        top.append((cx + (r+ww/2)*math.cos(a), cy + (r+ww/2)*math.sin(a)))
        bot.append((cx + (r-ww/2)*math.cos(a), cy + (r-ww/2)*math.sin(a)))
    c.set_source_rgb(0, 0, 0); poly(c, top + bot[::-1]); c.fill()
