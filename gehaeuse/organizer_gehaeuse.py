"""
Organizer-Gehäuse für das ES3C40P (4" ESP32-S3 Display, 112 x 61 mm)
Teile:  1) Frontrahmen   2) Rückdeckel   3) Ständer mit Sensorkammer (SHT31-D)
Parametrisch (CadQuery). Alle Maße in mm.

Koordinaten Gehäuse: Bildschirm-Vorderseite bei z=0, z wächst nach hinten.
"fx" = x-Position so, wie man von vorne auf den Bildschirm schaut (rechts = +).
Im CAD gilt x = -fx (Blick von vorne entgegen der z-Achse).
"""
import math
import cadquery as cq

# ===================== PARAMETER (bitte nachmessen) =====================
PCB_L, PCB_W, PCB_T = 112.2, 61.05, 1.6      # Platine
GLASS_L, GLASS_W    = 94.6, 60.9             # Glas/Touch-Scheibe
GLASS_FX            = 0.0                    # Versatz Glasmitte zur Platinenmitte (fx)
VA_L, VA_W          = 83.8, 56.0             # sichtbare Bildfläche
STACK               = 4.9   # MESSEN: Glasoberfläche bis Platinen-Vorderseite
HOLE_FX, HOLE_Y     = 51.1, 26.0             # Bohrungen: ±fx, ±y ab Platinenmitte
USB_SIDE            = +1                     # USB-C rechts (von vorne gesehen)
BTN_FX, BTN_Y       = 51.4, 14.5             # RESET (oben) / BOOT (unten), Rückseite

CLR        = 0.35   # Spiel Platine/Glas zur Wand
WALL       = 2.4
FRONT_T    = 2.0    # Stärke Frontblende
BACK_SPACE = 11.0   # Platz hinter der Platine (Stecker, Kabel)
COVER_T    = 2.4
COV_CLR    = 0.3    # Spiel Deckel in der Öffnung

WIN_L, WIN_W = VA_L + 2.2, VA_W + 1.6         # Fenster in der Blende
WIN_CH       = 1.0                            # Fase am Fenster (vorne)
POST_R       = 3.8                            # Schraubdome vorne
INSERT_D, INSERT_DEPTH = 4.0, 4.6             # Gewindeeinsatz M3 (Loch)
TUBE_R       = 4.0                            # Distanzrohre am Deckel
SCREW_D      = 3.3
CBORE_D, CBORE_DEPTH = 6.2, 3.0               # Senkung für M3-Zylinderkopf

USB_W, USB_H = 13.0, 7.5                      # Öffnung für den USB-C-Stecker

# Ständer
TILT    = 20.0    # Neigung nach hinten (Grad)
STAND_W = 110.0
LIP_H   = 14.5    # Höhe der vorderen Lippe
TAIL_U, TAIL_H = 72.0, 14.0
SUPPORT_T, SUPPORT_TOP_T = 8.0, 40.0
CASE_U0, CASE_V_LOW = 8.0, 4.0                # Lage der Gehäuse-Unterkante im Ständer
CH_X0, CH_X1 = -51.0, -21.0                   # Sensorkammer (x, von vorne gesehen links)
CH_U0, CH_U1, CH_H = 46.0, 68.0, 10.0
# ========================================================================

# abgeleitet
CX, CY = PCB_L / 2 + CLR, PCB_W / 2 + CLR
OX, OY = CX + WALL, CY + WALL
Z_PCB_F = FRONT_T + STACK
Z_PCB_B = Z_PCB_F + PCB_T
Z_CIN   = Z_PCB_B + BACK_SPACE
DEPTH   = Z_CIN + COVER_T
USB_ZC  = Z_PCB_B + 1.6
USB_Z0, USB_Z1 = USB_ZC - USB_H / 2, USB_ZC + USB_H / 2
X = lambda fx: -fx           # Frontansicht -> CAD

def box(x0, x1, y0, y1, z0, z1):
    return (cq.Workplane("XY").box(x1 - x0, y1 - y0, z1 - z0, centered=False)
            .translate((x0, y0, z0)))

def cyl(x, y, z0, z1, r):
    return cq.Workplane("XY").workplane(offset=z0).center(x, y).circle(r).extrude(z1 - z0)

HOLES = [(X(sx * HOLE_FX), sy * HOLE_Y) for sx in (1, -1) for sy in (1, -1)]


# ---------------------------------------------------------------- Frontrahmen
def make_front():
    s = cq.Workplane("XY").rect(2 * OX, 2 * OY).extrude(DEPTH)
    s = s.edges("|Z").chamfer(4.0)                 # kantige Ecken
    s = s.faces("<Z").edges().chamfer(1.4)          # Vorderkante
    s = s.faces(">Z").edges().chamfer(0.6)
    s = s.cut(box(-CX, CX, -CY, CY, FRONT_T, DEPTH + 1))

    # Fenster mit Fase
    gx = X(GLASS_FX)
    win = (cq.Workplane("XY").center(gx, 0).rect(WIN_L + 2 * WIN_CH, WIN_W + 2 * WIN_CH)
           .workplane(offset=WIN_CH).rect(WIN_L, WIN_W).loft())
    s = s.cut(win).cut(box(gx - WIN_L / 2, gx + WIN_L / 2, -WIN_W / 2, WIN_W / 2, 0, FRONT_T + 0.5))

    # Schraubdome (zur Glaskante hin abgeflacht)
    gl_edge = GLASS_L / 2 + 0.6
    for hx, hy in HOLES:
        sg = 1 if hx > 0 else -1
        post = cyl(hx, hy, FRONT_T - 0.2, Z_PCB_F, POST_R)
        keep = box(min(sg * gl_edge, sg * CX), max(sg * gl_edge, sg * CX), -CY, CY, 0, Z_PCB_F)
        s = s.union(post.intersect(keep.translate((gx, 0, 0))))
        s = s.cut(cyl(hx, hy, Z_PCB_F - INSERT_DEPTH, Z_PCB_F + 0.1, INSERT_D / 2))

    # USB-C-Öffnung (nach hinten offen, der Deckel schließt sie oben)
    ux = X(USB_SIDE * 1.0)
    xa, xb = (-OX - 1, -CX + 1) if ux < 0 else (CX - 1, OX + 1)
    s = s.cut(box(xa, xb, -USB_W / 2, USB_W / 2, USB_Z0, DEPTH + 1))

    # Lüftungsschlitze in der oberen Wand
    for i in range(-5, 6):
        x = i * 7.0
        s = s.cut(box(x - 1.0, x + 1.0, CY - 1, OY + 1, Z_PCB_B + 1.5, Z_CIN - 1.0))
    return s


# ---------------------------------------------------------------- Rückdeckel
def make_cover():
    hx_, hy_ = CX - COV_CLR, CY - COV_CLR
    c = box(-hx_, hx_, -hy_, hy_, Z_CIN, DEPTH)
    c = c.faces(">Z").edges().chamfer(0.6)
    # Distanzrohre: drücken die Platine gegen die Front
    for hx, hy in HOLES:
        c = c.union(cyl(hx, hy, Z_PCB_B, Z_CIN + 0.1, TUBE_R))
    # Zunge füllt den USB-Schlitz oberhalb des Steckers
    ux = X(USB_SIDE * 1.0)
    tw = USB_W / 2 - 0.2
    xa, xb = (-OX + 0.05, -hx_ + 0.5) if ux < 0 else (hx_ - 0.5, OX - 0.05)
    c = c.union(box(xa, xb, -tw, tw, USB_Z1 + 0.2, DEPTH))
    # Schraublöcher + Senkungen
    for hx, hy in HOLES:
        c = c.cut(cyl(hx, hy, Z_PCB_B - 1, DEPTH + 1, SCREW_D / 2))
        c = c.cut(cyl(hx, hy, DEPTH - CBORE_DEPTH, DEPTH + 1, CBORE_D / 2))
    # Löcher für RESET/BOOT (mit Büroklammer drücken)
    for by in (BTN_Y, -BTN_Y):
        c = c.cut(cyl(X(USB_SIDE * BTN_FX), by, Z_CIN - 1, DEPTH + 1, 1.3))
    # Kabeldurchführung Sensor (von vorne gesehen links oben, über dem Ständer)
    c = c.cut(cyl(X(-44.0), 14.0, Z_CIN - 1, DEPTH + 1, 3.0))
    # schräge Lüftungsschlitze (oben, nicht vom Ständer verdeckt)
    for i in range(-6, 7):
        fx = i * 6.0
        pts = [(X(fx) - 1.3 - 2.5, 10.0), (X(fx) + 1.3 - 2.5, 10.0),
               (X(fx) + 1.3 + 2.5, 24.0), (X(fx) - 1.3 + 2.5, 24.0)]
        slot = cq.Workplane("XY").workplane(offset=Z_CIN - 1).polyline(pts).close().extrude(COVER_T + 2)
        c = c.cut(slot)
    return c


# ---------------------------------------------------------------- Ständer
a = math.radians(TILT)
ca, sa = math.cos(a), math.sin(a)
V0 = CASE_V_LOW + DEPTH * sa          # Höhe der vorderen Unterkante

def case_to_stand():
    """Matrix: Gehäusekoordinaten -> Ständerkoordinaten (X rechts, Y nach hinten, Z hoch)."""
    ty = CASE_U0 + OY * sa
    tz = V0 + OY * ca
    return cq.Matrix([[-1, 0, 0, 0], [0, sa, ca, ty], [0, ca, -sa, tz]])

def transform_to_stand(shape):
    from OCP.gp import gp_Trsf
    from OCP.BRepBuilderAPI import BRepBuilderAPI_Transform
    tr = gp_Trsf()
    tr.SetValues(-1, 0, 0, 0,
                 0, sa, ca, CASE_U0 + OY * sa,
                 0, ca, -sa, V0 + OY * ca)
    # gp_Trsf verlangt Determinante +1 -> passt (Spiegelung x und Spiegelung yz)
    return cq.Shape.cast(BRepBuilderAPI_Transform(shape.wrapped, tr, True).Shape())

def uv_case(s, t):
    return (CASE_U0 + s * ca + t * sa, V0 - s * sa + t * ca)

def make_stand():
    rb = uv_case(DEPTH + SUPPORT_T, 0)                       # Rückseite der Stütze, unten
    t_tail = (TAIL_H - rb[1]) / ca
    p3 = (rb[0] + t_tail * sa, TAIL_H)
    p4 = uv_case(DEPTH + SUPPORT_T, SUPPORT_TOP_T)
    p5 = uv_case(DEPTH, SUPPORT_TOP_T)
    inner1 = uv_case(5.0, 22.0)
    inner2 = uv_case(2.5, 4.0)
    pts = [(0, 0), (TAIL_U, 0), (TAIL_U, TAIL_H), p3, p4, p5, inner1, inner2,
           (3.0, LIP_H), (0, LIP_H - 6.5)]
    prof = cq.Workplane("YZ").polyline(pts).close().extrude(STAND_W).translate((-STAND_W / 2, 0, 0))
    st = prof
    # Gehäuse ausschneiden (mit 0,5 mm Luft)
    cut = box(-OX - 20, OX + 20, -OY - 0.5, OY + 40, -0.5, DEPTH + 0.5).val()
    cut = transform_to_stand(cut)
    st = st.cut(cq.Workplane().add(cut))
    # Kanten brechen
    try:
        st = st.edges("|X").chamfer(0.8)
    except Exception:
        pass
    # Sensorkammer (unten offen) + Lüftung
    st = st.cut(box(CH_X0, CH_X1, CH_U0, CH_U1, -1, CH_H))
    for i in range(6):
        x = CH_X0 + 3 + i * 4.6
        st = st.cut(box(x, x + 2.0, CH_U1 - 1, TAIL_U + 1, 1.5, CH_H - 1.5))      # hinten
    for i in range(4):
        u = CH_U0 + 2 + i * 5.0
        st = st.cut(box(-STAND_W / 2 - 1, CH_X0 + 1, u, u + 2.0, 1.5, CH_H - 1.5))  # Seite
    # Kabelloch im Kammerdach
    st = st.cut(cyl(-44.0, 50.0, CH_H - 1, TAIL_H + 1, 2.8))
    # Mulden für Gummifüße (Ø10 x 1 mm)
    for fx in (-STAND_W / 2 + 10, STAND_W / 2 - 10):
        for fu in (6.0, TAIL_U - 6.0):
            if CH_X0 - 6 < fx < CH_X1 + 6 and CH_U0 - 6 < fu < CH_U1 + 6:
                continue
            st = st.cut(cyl(fx, fu, -1, 1.0, 5.2))
    return st


# ---------------------------------------------------------------- Platinen-Dummy (zur Kontrolle)
def make_dummy():
    gx = X(GLASS_FX)
    d = box(-PCB_L / 2, PCB_L / 2, -PCB_W / 2, PCB_W / 2, Z_PCB_F, Z_PCB_B)
    d = d.union(box(gx - GLASS_L / 2, gx + GLASS_L / 2, -GLASS_W / 2, GLASS_W / 2, FRONT_T + 0.02, Z_PCB_F))
    ux = X(USB_SIDE * 1.0)
    x0, x1 = (-PCB_L / 2 - 2.6, -PCB_L / 2 + 5) if ux < 0 else (PCB_L / 2 - 5, PCB_L / 2 + 2.6)
    d = d.union(box(x0, x1, -4.5, 4.5, Z_PCB_B, Z_PCB_B + 3.2))   # USB-C-Buchse
    return d


if __name__ == "__main__":
    import os, sys
    out = sys.argv[1] if len(sys.argv) > 1 else "out"
    os.makedirs(out, exist_ok=True)
    front, cover, stand = make_front(), make_cover(), make_stand()
    # Druckausrichtung
    cq.exporters.export(front, f"{out}/1_frontrahmen.stl", tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(cover.rotate((0, 0, 0), (1, 0, 0), 180).translate((0, 0, DEPTH)),
                        f"{out}/2_rueckdeckel.stl", tolerance=0.02, angularTolerance=0.1)
    cq.exporters.export(stand, f"{out}/3_staender.stl", tolerance=0.02, angularTolerance=0.1)
    print("Tiefe Gehäuse:", round(DEPTH, 2), " Außenmaß:", round(2 * OX, 1), "x", round(2 * OY, 1))
