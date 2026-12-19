# Gera as pontas dos pincéis "efeitos de impacto" (bolhas, estilhaços, respingos) como .gih
import cairocffi as cairo, math, random, struct, sys, os
from organico import ink_outline, ink_solid, crescent, resample
S = 256  # lado de cada célula (px)

def surf():
    s = cairo.ImageSurface(cairo.FORMAT_ARGB32, S, S); c = cairo.Context(s)
    c.set_antialias(cairo.ANTIALIAS_GRAY); return s, c

def rgba_bytes(s):
    s.flush(); w, h, st = s.get_width(), s.get_height(), s.get_stride(); d = bytes(s.get_data())
    out = bytearray()
    for y in range(h):
        for x in range(w):
            b, g, r, a = d[y*st+x*4:y*st+x*4+4]
            if a: r, g, b = min(255, r*255//a), min(255, g*255//a), min(255, b*255//a)
            out += bytes((r, g, b, a))
    return bytes(out)

def gbr(name, s, spacing=100):
    n = name.encode() + b'\0'
    hdr = struct.pack('>IIIIIII', 28 + len(n), 2, s.get_width(), s.get_height(), 4, 0x47494D50, spacing)
    return hdr + n + rgba_bytes(s)

def gih(path, name, cells):
    head = f"{name}\n{len(cells)} ncells:{len(cells)} cellwidth:{S} cellheight:{S} step:0 dim:1 cols:1 rows:1 placement:constant rank0:{len(cells)} sel0:random\n"
    with open(path, 'wb') as f:
        f.write(head.encode())
        for i, s in enumerate(cells): f.write(gbr(f"{name} {i}", s))

def fit(pts, frac):
    xs=[p[0] for p in pts]; ys=[p[1] for p in pts]
    w=max(xs)-min(xs); h=max(ys)-min(ys); k=(S*frac)/max(w,h,1)
    mx=(max(xs)+min(xs))/2; my=(max(ys)+min(ys))/2
    return [((x-mx)*k+S/2,(y-my)*k+S/2) for x,y in pts]

def ink(c): c.set_source_rgb(0, 0, 0)
def paper(c): c.set_source_rgb(1, 1, 253/255)  # quase branco: faz o Krita usar as cores da ponta

def blob_path(c, cx, cy, rx, ry, rot, wob, rnd, n=48):
    # elipse levemente irregular (feita à mão, não de régua)
    ph = [rnd.uniform(0, 6.28) for _ in range(3)]
    for i in range(n + 1):
        t = 2 * math.pi * i / n
        k = 1 + wob * (0.5*math.sin(2*t+ph[0]) + 0.3*math.sin(3*t+ph[1]) + 0.2*math.sin(5*t+ph[2]))
        x, y = rx*k*math.cos(t), ry*k*math.sin(t)
        X = cx + x*math.cos(rot) - y*math.sin(rot); Y = cy + x*math.sin(rot) + y*math.cos(rot)
        (c.move_to if i == 0 else c.line_to)(X, Y)
    c.close_path()

def bubble(rnd, kind):
    s, c = surf(); cx = cy = S/2
    if kind == 'gota':
        # gota clássica: corpo redondo e ponta fina
        m = rnd.uniform(1.3, 2.6); rot = rnd.uniform(0, 6.28); pts = []
        for i in range(90):
            t = 2*math.pi*i/90
            x = math.cos(t); y = math.sin(t) * abs(math.sin(t/2)) ** m
            pts.append((x*math.cos(rot) - y*math.sin(rot), x*math.sin(rot) + y*math.cos(rot)))
        pts = fit(pts, rnd.uniform(0.62, 0.86))
        c.move_to(*pts[0]); [c.line_to(*p) for p in pts[1:]]; c.close_path()
    else:
        r = rnd.uniform(56, 86); asp = rnd.uniform(0.45, 1.0) if kind == 'oval' else rnd.uniform(0.85, 1.0)
        blob_path(c, cx, cy, r, r*asp, rnd.uniform(0, 6.28), rnd.uniform(0.03, 0.10), rnd)
    lw = rnd.uniform(11, 19)
    pts = []
    # recupera o caminho que acabou de ser montado
    for kind_, xy in c.copy_path_flat():
        if xy: pts.append(xy)
    c.new_path()
    if len(pts) > 2 and pts[0] == pts[-1]: pts = pts[:-1]
    light = ink_outline(c, pts, rnd, lw)
    if rnd.random() < 0.55:
        # brilho em meia-lua do lado da luz
        n = len(pts); cx = sum(p[0] for p in pts)/n; cy = sum(p[1] for p in pts)/n
        rr = min(max(abs(p[0]-cx) for p in pts), max(abs(p[1]-cy) for p in pts))*0.62
        crescent(c, cx, cy, rr, light + rnd.uniform(-0.6, 0.0), rnd.uniform(0.6, 1.2), lw*0.55)
    return s

def shard(rnd, style):
    s, c = surf(); cx = cy = S/2
    L = rnd.uniform(80, 96); Wd = L * rnd.uniform(0.18, 0.55); rot = rnd.uniform(0, 6.28)
    nv = rnd.choice([3, 3, 3, 4, 4, 5])
    pts = []
    for i in range(nv):
        t = 2*math.pi*i/nv + rnd.uniform(-0.35, 0.35)
        rad = (L if i == 0 else rnd.uniform(0.35, 1.0) * (Wd if i % 2 else L*0.6))
        x, y = rad*math.cos(t), rad*math.sin(t)*(Wd/L*1.6 if i else 1)
        pts.append((cx + x*math.cos(rot) - y*math.sin(rot), cy + x*math.sin(rot) + y*math.cos(rot)))
    pts = fit(pts, rnd.uniform(0.70, 0.90))
    if style == 'cheio':
        ink_solid(c, pts, rnd, rnd.uniform(0.6, 1.4))
    else:
        ink_outline(c, pts, rnd, rnd.uniform(6, 11), gaps=False)
        if rnd.random() < 0.75:
            # risco interno de reflexo, afinando nas pontas
            a, b = pts[0], pts[len(pts)//2]
            m1 = (a[0]*0.78 + b[0]*0.22, a[1]*0.78 + b[1]*0.22); m2 = (a[0]*0.30 + b[0]*0.70, a[1]*0.30 + b[1]*0.70)
            dx, dy = m2[0]-m1[0], m2[1]-m1[1]; L = math.hypot(dx, dy) or 1; nx, ny = -dy/L, dx/L
            w = rnd.uniform(3, 6); top = []; bot = []
            for i in range(21):
                t = i/20; ww = w*math.sin(math.pi*t)**0.7
                x, y = m1[0]+dx*t, m1[1]+dy*t
                top.append((x+nx*ww/2, y+ny*ww/2)); bot.append((x-nx*ww/2, y-ny*ww/2))
            c.set_source_rgb(0, 0, 0); c.move_to(*top[0]); [c.line_to(*p) for p in top[1:] + bot[::-1]]; c.close_path(); c.fill()
    return s

def speck(rnd):
    s, c = surf()
    k = rnd.random()
    if k < 0.45:
        pts = []
        ph = [rnd.uniform(0, 6.28) for _ in range(3)]; asp = rnd.uniform(0.55, 1.0)
        for i in range(48):
            t = 2*math.pi*i/48; kk = 1 + 0.12*(math.sin(2*t+ph[0]) + 0.5*math.sin(3*t+ph[1]))
            pts.append((kk*math.cos(t), kk*math.sin(t)*asp))
        frac = rnd.uniform(0.25, 0.75)
    elif k < 0.75:
        # vírgula/risco: grossa numa ponta, fina na outra
        pts = []; rot = rnd.uniform(0, 6.28); bend = rnd.uniform(-0.25, 0.25)
        top = []; bot = []
        for i in range(41):
            t = i/40; x = t*2 - 1; y = bend*(1 - x*x)
            w = 0.16*(1 - t)**0.7 * math.sin(math.pi*min(1, t*4 + 0.05))**0.5 + 0.022
            top.append((x, y + w)); bot.append((x, y - w))
        pts = [(x*math.cos(rot) - y*math.sin(rot), x*math.sin(rot) + y*math.cos(rot)) for x, y in top + bot[::-1]]
        frac = rnd.uniform(0.55, 0.9)
    else:
        rot = rnd.uniform(0, 6.28); pts = []
        for i in range(3):
            t = rot + 2*math.pi*i/3 + rnd.uniform(-0.35, 0.35); r = rnd.uniform(0.6, 1.0)
            pts.append((r*math.cos(t), r*math.sin(t)))
        frac = rnd.uniform(0.3, 0.7)
    pts = fit(pts, frac)
    ink_solid(c, pts, rnd, rnd.uniform(1.0, 2.2))
    if k < 0.45 and rnd.random() < 0.5:
        # gotinhas soltas em volta
        for _ in range(rnd.randint(1, 3)):
            a = rnd.uniform(0, 6.28); d = S*frac*rnd.uniform(0.55, 0.75); r = rnd.uniform(3, 8)
            x, y = S/2 + d*math.cos(a), S/2 + d*math.sin(a)
            if 8 < x < S-8 and 8 < y < S-8:
                ink_solid(c, [(x + r*math.cos(2*math.pi*i/16), y + r*math.sin(2*math.pi*i/16)*rnd.uniform(0.7,1)) for i in range(16)], rnd, 0.6)
    return s


def gota_veloz(rnd):
    """gota que aponta para trás do movimento (eixo +x = direção do traço)"""
    s, c = surf()
    m = rnd.uniform(1.6, 3.4); pts = []
    for i in range(90):
        t = 2*math.pi*i/90
        x = math.cos(t); y = math.sin(t) * abs(math.sin(t/2)) ** m * rnd.uniform(0.98, 1.02)
        pts.append((-x, y * rnd.uniform(0.62, 0.62)))   # ponta para trás (-x)
    pts = fit(pts, rnd.uniform(0.55, 0.88))
    ink_outline(c, pts, rnd, rnd.uniform(10, 16), light=math.pi/2, gaps=False)
    # fecha a ponta da cauda em preto (sem fiapo branco)
    tip = min(pts, key=lambda p: p[0])
    c.set_source_rgb(0, 0, 0); c.move_to(tip[0] - 2, tip[1]); c.line_to(tip[0] + 22, tip[1] - 3.2); c.line_to(tip[0] + 22, tip[1] + 3.2); c.close_path(); c.fill()
    if rnd.random() < 0.45:
        # satélites: gotinhas atrás e à frente
        for _ in range(rnd.randint(1, 2)):
            r = rnd.uniform(7, 13); x = S/2 + rnd.choice([-1, 1])*rnd.uniform(70, 100); y = S/2 + rnd.uniform(-34, 34)
            if 14 < x < S-14:
                sat = [(x + r*1.25*math.cos(2*math.pi*k/40), y + r*math.sin(2*math.pi*k/40)) for k in range(40)]
                ink_outline(c, sat, rnd, 5, light=math.pi/2, gaps=False)
    return s

def pilula(rnd):
    """gota de velocidade sem contorno, como as manchas brancas da arte de referência (borda dura)"""
    s, c = surf()
    L = rnd.uniform(0.5, 0.92); asp = rnd.uniform(0.10, 0.26); pts = []
    for i in range(80):
        t = 2*math.pi*i/80
        x = math.cos(t); y = math.sin(t) * asp * (1 + 0.25*math.cos(t))   # um lado mais gordo
        pts.append((x, y))
    pts = fit(pts, L)
    ink_solid(c, pts, rnd, 0.8)
    return s

def pedra(rnd):
    """caco de pedra 3D: face de cima branca, lado de baixo hachurado, base preta"""
    s, c = surf()
    n = rnd.randint(5, 7); R = rnd.uniform(0.62, 0.86) * S/2; top = []
    for i in range(n):
        a = 2*math.pi*i/n + rnd.uniform(-0.25, 0.25); r = R*rnd.uniform(0.70, 1.0)
        top.append((S/2 + r*math.cos(a), S/2 - 14 + r*math.sin(a)*rnd.uniform(0.55, 0.75)))
    depth = rnd.uniform(16, 30)
    # silhueta = topo + topo deslocado para baixo (casco convexo simples)
    allp = top + [(x, y + depth) for x, y in top]
    cxm = sum(p[0] for p in allp)/len(allp); cym = sum(p[1] for p in allp)/len(allp)
    allp.sort(key=lambda p: math.atan2(p[1]-cym, p[0]-cxm))
    hull = []
    for p in sorted(allp):
        while len(hull) >= 2 and (hull[-1][0]-hull[-2][0])*(p[1]-hull[-2][1]) - (hull[-1][1]-hull[-2][1])*(p[0]-hull[-2][0]) <= 0: hull.pop()
        hull.append(p)
    up = []
    for p in sorted(allp, reverse=True):
        while len(up) >= 2 and (up[-1][0]-up[-2][0])*(p[1]-up[-2][1]) - (up[-1][1]-up[-2][1])*(p[0]-up[-2][0]) <= 0: up.pop()
        up.append(p)
    hull = hull[:-1] + up[:-1]
    # lado (silhueta inteira) em branco com hachura, depois o topo por cima
    c.set_source_rgb(1, 1, 253/255); c.move_to(*hull[0]); [c.line_to(*p) for p in hull[1:]]; c.close_path(); c.fill_preserve()
    c.save(); c.clip()
    c.set_source_rgb(0, 0, 0); c.set_line_width(rnd.uniform(2.2, 3.4))
    for k in range(-S, S, 7):
        c.move_to(k, S); c.line_to(k + S*0.6, 0); c.stroke()
    c.restore()
    ink_outline(c, hull, rnd, rnd.uniform(8, 13), fill_white=False, light=math.pi/2, gaps=False)
    ink_outline(c, top, rnd, rnd.uniform(6, 10), light=math.pi/2, gaps=False)
    return s

def confete(rnd):
    """pedacinhos pequenos (retângulos, lascas, pontos) — usam a cor escolhida"""
    s, c = surf()
    k = rnd.random(); cx = cy = S/2
    if k < 0.5:
        w = rnd.uniform(0.15, 0.45)*S; h = w*rnd.uniform(0.25, 0.6); a = rnd.uniform(0, 3.14)
        pts = [(cx + dx*math.cos(a) - dy*math.sin(a), cy + dx*math.sin(a) + dy*math.cos(a))
               for dx, dy in [(-w/2, -h/2), (w/2, -h/2*rnd.uniform(0.6, 1)), (w/2, h/2), (-w/2, h/2*rnd.uniform(0.6, 1))]]
    elif k < 0.8:
        r = rnd.uniform(0.06, 0.18)*S; pts = [(cx + r*math.cos(2*math.pi*i/20), cy + r*math.sin(2*math.pi*i/20)*rnd.uniform(0.6, 1)) for i in range(20)]
    else:
        r = rnd.uniform(0.12, 0.3)*S; a = rnd.uniform(0, 6.28)
        pts = [(cx + r*math.cos(a + 2*math.pi*i/3 + rnd.uniform(-0.3, 0.3)), cy + r*math.sin(a + 2*math.pi*i/3)) for i in range(3)]
    ink_solid(c, pts, rnd, 0.7)
    return s

def fios(rnd):
    """ponta de 3 pontos em coluna: com o giro seguindo o traço vira 3 fios paralelos de pesos diferentes"""
    s, c = surf()
    ys = [-38, 0, 30]; rs = [9, 5.5, 3.2]
    rnd.shuffle(rs)
    for y, r in zip(ys, rs):
        c.set_source_rgb(0, 0, 0); c.arc(S/2, S/2 + y, r, 0, 2*math.pi); c.fill()
    return s

rnd = random.Random(1987)
bolhas = [bubble(rnd, k) for k in ['redonda']*7 + ['oval']*7 + ['gota']*10]
estilh = [shard(rnd, 'cheio') for _ in range(14)] + [shard(rnd, 'vazado') for _ in range(10)]
resp = [speck(rnd) for _ in range(24)]
os.makedirs('brushes', exist_ok=True)
gih('brushes/nanquim_bolhas.gih', 'Nanquim Bolhas', bolhas)
gih('brushes/nanquim_estilhacos.gih', 'Nanquim Estilhacos', estilh)
gih('brushes/nanquim_respingos.gih', 'Nanquim Respingos', resp)
velozes = [gota_veloz(rnd) for _ in range(20)]
pilulas = [pilula(rnd) for _ in range(12)]
pedras = [pedra(rnd) for _ in range(14)]
confetes = [confete(rnd) for _ in range(20)]
gih('brushes/nanquim_gotas_velozes.gih', 'Nanquim Gotas Velozes', velozes)
gih('brushes/nanquim_velocidade.gih', 'Nanquim Velocidade', pilulas)
gih('brushes/nanquim_pedras.gih', 'Nanquim Pedras', pedras)
gih('brushes/nanquim_confete.gih', 'Nanquim Confete', confetes)
gih('brushes/nanquim_fios.gih', 'Nanquim Fios', [fios(random.Random(7))])
mix = bolhas[::2] + estilh[::2] + resp[::2] + pedras[::3]
gih('brushes/nanquim_detritos.gih', 'Nanquim Detritos', mix)
# folha de contato para conferir
for nm, cells in [('bolhas', bolhas), ('estilhacos', estilh), ('respingos', resp), ('velozes', velozes), ('pilulas', pilulas), ('pedras', pedras), ('confete', confetes)]:
    sheet = cairo.ImageSurface(cairo.FORMAT_ARGB32, S*8, S*3); c = cairo.Context(sheet)
    c.set_source_rgb(0.55, 0.55, 0.55); c.paint()
    for i, s in enumerate(cells): c.set_source_surface(s, (i % 8)*S, (i//8)*S); c.paint()
    sheet.write_to_png(f'folha_{nm}.png')
print('ok')
