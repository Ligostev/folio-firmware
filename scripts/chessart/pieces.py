# Original flat-icon chess set, 48x48, upright. Generated, not traced.
# Each piece yields: ink (black pixels), paper (pixels forced white), halo (for the selected square).
import os

import numpy as np
from PIL import Image, ImageDraw

N = 48
S = 4  # supersampling factor


def shape(fn):
    """Draw at N*S with coordinates given in 0..48 units, downsample to a 48x48 bool mask."""
    img = Image.new('L', (N * S, N * S), 0)
    d = ImageDraw.Draw(img)

    class D:
        def poly(self, pts, c=255):
            d.polygon([(x * S, y * S) for x, y in pts], fill=c)

        def ell(self, x0, y0, x1, y1, c=255):
            d.ellipse([x0 * S, y0 * S, x1 * S, y1 * S], fill=c)

        def rect(self, x0, y0, x1, y1, r=0, c=255):
            if r:
                d.rounded_rectangle([x0 * S, y0 * S, x1 * S, y1 * S], radius=r * S, fill=c)
            else:
                d.rectangle([x0 * S, y0 * S, x1 * S, y1 * S], fill=c)

    fn(D())
    small = img.resize((N, N), Image.BOX)
    return np.array(small) >= 128


def erode(a, k):
    for _ in range(k):
        b = a.copy()
        b[1:, :] &= a[:-1, :]
        b[:-1, :] &= a[1:, :]
        b[:, 1:] &= a[:, :-1]
        b[:, :-1] &= a[:, 1:]
        a = b
    return a


def dilate(a, k):
    return ~erode(~a, k)


def lines(fn):
    """Detail strokes drawn directly at 48x48 (crisp 1-2 px lines)."""
    img = Image.new('1', (N, N), 0)
    fn(ImageDraw.Draw(img))
    return np.array(img, bool)


# ---- shapes -------------------------------------------------------------

def plinth(d, w=15):
    d.rect(24 - w, 41, 24 + w, 46, r=1)


def king(d):
    d.rect(22.5, 2, 25.5, 12)            # cross
    d.rect(19, 4.5, 29, 7.5)
    d.ell(19, 10, 29, 18)                 # centre boss
    d.ell(6, 14, 26, 34)                  # left lobe
    d.ell(22, 14, 42, 34)                 # right lobe
    d.poly([(10, 28), (38, 28), (36, 37), (12, 37)])
    d.rect(10, 35, 38, 41, r=1)           # band
    plinth(d)


def king_lines(d):
    d.line([(12, 35), (36, 35)], fill=1)
    d.line([(24, 18), (24, 34)], fill=1)


def queen(d):
    tips = [(7, 11), (15, 6), (24, 4), (33, 6), (41, 11)]
    for x, y in tips:
        d.ell(x - 3, y - 3, x + 3, y + 3)
    d.poly([(7, 11), (13, 26), (15, 6), (20, 24), (24, 4), (28, 24), (33, 6), (35, 26), (41, 11), (36, 35), (12, 35)])
    d.rect(11, 34, 37, 41, r=1)
    plinth(d)


def queen_lines(d):
    d.line([(13, 34), (35, 34)], fill=1)


def bishop(d):
    d.ell(21.5, 0, 26.5, 5)               # top ball
    d.ell(17, 5, 31, 20.5)                # slim mitre
    d.poly([(18.5, 12), (29.5, 12), (24, 3.5)])
    d.rect(20.5, 19, 27.5, 23)            # neck
    d.rect(14.5, 22, 33.5, 26.5, r=1.5)   # collar
    d.poly([(20.5, 26), (27.5, 26), (33, 41), (15, 41)])
    plinth(d)


def bishop_lines(d):
    d.line([(21, 15), (27, 9)], fill=1, width=1)
    d.line([(22, 15), (28, 9)], fill=1, width=1)


def knight(d):
    d.poly([
        (16, 41), (17, 35), (19, 30), (21, 26),            # chest and throat
        (16, 29), (11, 31), (6, 31), (3, 28), (3, 25),     # jaw, mouth, nose
        (6, 21), (10, 15), (14, 10),                        # face bridge
        (15, 3), (18, 7), (21, 2), (23, 7),                 # two ears
        (28, 9), (32, 13), (35, 19), (36, 27), (36, 41)])  # mane line down the neck
    plinth(d)


def knight_lines(d):
    d.ellipse([13, 12, 16, 15], fill=1)    # eye
    d.line([(4, 26), (6, 26)], fill=1)     # nostril
    d.line([(5, 30), (8, 29)], fill=1)     # mouth
    d.line([(24, 9), (29, 13), (31, 19), (32, 27), (32, 37)], fill=1)  # mane


def rook(d):
    d.rect(11, 4, 37, 15)
    d.rect(16, 4, 20, 9, c=0)             # crenel gaps
    d.rect(28, 4, 32, 9, c=0)
    d.poly([(14, 15), (34, 15), (32, 19), (16, 19)])
    d.rect(16, 18, 32, 35)
    d.rect(12, 34, 36, 41, r=1)
    plinth(d)


def rook_lines(d):
    d.line([(14, 15), (34, 15)], fill=1)
    d.line([(14, 35), (34, 35)], fill=1)


def pawn(d):
    d.ell(18, 12, 30, 24)
    d.rect(16, 23, 32, 27, r=1)
    d.poly([(20, 26), (28, 26), (32, 37), (16, 37)])
    d.rect(13, 36, 35, 41, r=1)
    plinth(d, 13)


def pawn_lines(d):
    d.line([(18, 25), (30, 25)], fill=1)


PIECES = [('KING', king, king_lines), ('QUEEN', queen, queen_lines), ('ROOK', rook, rook_lines),
          ('BISHOP', bishop, bishop_lines), ('KNIGHT', knight, knight_lines), ('PAWN', pawn, pawn_lines)]


def king_cross(d):
    d.rect(22.5, 2, 25.5, 12)
    d.rect(19, 4.5, 29, 7.5)


def fill_holes(a):
    """Silhouette with enclosed white areas filled (flood fill from the border)."""
    outside = np.zeros_like(a)
    outside[0, :] = outside[-1, :] = outside[:, 0] = outside[:, -1] = True
    outside &= ~a
    while True:
        grown = dilate(outside, 1) & ~a
        if (grown == outside).all():
            return ~outside
        outside = grown


def pixel_art(name):
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), name)
    rows = [l.rstrip('\n') for l in open(path) if l.strip()]
    return np.array([[ch == '#' for ch in r] for r in rows], bool)


def render_pixel_art(art, white_art, white):
    """Hand-drawn piece: both colours are drawn by hand; the silhouette comes from the black art."""
    sil = fill_holes(art)
    det = sil & ~art
    if white:
        ink = white_art.copy()
        paper = fill_holes(sil | ink) & ~ink
    else:
        ink = art.copy()
        paper = det.copy()
    paper |= dilate(sil, 1) & ~sil & ~ink
    halo = dilate(sil, 2) & ~ink
    return ink, paper, halo


HAND_DRAWN = {knight: 'knight', bishop: 'bishop', king: 'king', queen: 'queen', rook: 'rook', pawn: 'pawn'}


def render(fn, detail, white):
    if fn in HAND_DRAWN:
        name = HAND_DRAWN[fn]
        return render_pixel_art(pixel_art(name + '_pixels.txt'), pixel_art(name + '_pixels_white.txt'), white)
    sil = shape(fn)
    solid = shape(king_cross) if fn is king else np.zeros_like(sil)
    det = lines(detail) & erode(sil, 1)
    inner = erode(sil, 2)
    if white:
        ink = (sil & ~inner) | det | solid
        paper = sil & ~ink
    else:
        # black piece: solid with white detail strokes
        ink = sil & ~det
        paper = det.copy()
    paper |= dilate(sil, 1) & ~sil   # thin white rim keeps the edge readable on hatched squares
    halo = dilate(sil, 2) & ~ink
    return ink, paper, halo


OUT = 56          # on-screen cell / sprite size
BASE_ROW = OUT - 2
SCALE = (OUT - 2) / 42   # art is drawn on a 48 grid; the tallest piece (king, 42 rows) fills the cell
THIN_ROWS = {'king': 11, 'queen': 17, 'rook': 4, 'bishop': 6, 'pawn': 0, 'knight': 8}  # rows (48 grid) with fine parts


def warp(mask, thresh=0.5):
    """Resample a 48-grid mask onto the OUT grid (bilinear, then threshold) so edges stay even."""
    import cv2
    m = np.float32([[SCALE, 0, OUT / 2 - 24 * SCALE], [0, SCALE, BASE_ROW + 1 - 47 * SCALE]])
    src = cv2.resize(mask.astype(np.float32), None, fx=4, fy=4, interpolation=cv2.INTER_NEAREST)
    m4 = m.copy()
    m4[:, :2] /= 4
    m4[:, :2] *= 1  # src pixels are 1/4 size now
    out = cv2.warpAffine(src, m4, (OUT, OUT), flags=cv2.INTER_AREA if False else cv2.INTER_LINEAR)
    return out >= thresh


def skeleton(mask):
    from skimage.morphology import skeletonize
    return skeletonize(mask)


KEEP_WHITE_ART = ('knight', 'bishop')


def render_native(name, white):
    art = pixel_art(name + '_pixels.txt')
    sil48 = fill_holes(art)
    sil = warp(sil48)
    sil = fill_holes(sil)
    det48 = sil48 & ~art
    det = (warp(det48, 0.5) | skeleton(warp(det48, 0.3))) & erode(sil, 1)   # keep blobs (eye), thin lines stay 1px
    if white:
        inner = erode(sil, 2)
        thin_end = int(round(BASE_ROW + 1 - (47 - THIN_ROWS[name]) * SCALE))
        if thin_end > 0:
            inner[:thin_end] = erode(sil, 1)[:thin_end]
        ink = (sil & ~inner) | det
        if name in KEEP_WHITE_ART:
            # hand-drawn white version: keep its own inner strokes (mane, eye, slit)
            white_art = pixel_art(name + '_pixels_white.txt')
            strokes = skeleton(warp(white_art & erode(sil48, 2), 0.35)) & erode(sil, 2)
            ink |= strokes
        paper = sil & ~ink
    else:
        ink = sil & ~det
        paper = det.copy()
    paper |= dilate(sil, 1) & ~sil & ~ink
    halo = dilate(sil, 2) & ~ink
    return ink, paper, halo


def all_pieces():
    names = {king: 'king', queen: 'queen', rook: 'rook', bishop: 'bishop', knight: 'knight', pawn: 'pawn'}
    return {('W' if w else 'B') + '_' + n: render_native(names[fn], w)
            for n, fn, det in PIECES for w in (True, False)}


def preview(path, scale=4):
    p = all_pieces()
    tiles = []
    for c in 'WB':
        row = []
        for n, _, _ in PIECES:
            ink, paper, _ = p[c + '_' + n]
            for bg in ('light', 'dark'):
                t = np.full((OUT, OUT), 255, np.uint8)
                if bg == 'dark':
                    t[::3, :] = 0
                t[paper] = 255
                t[ink] = 0
                row.append(np.pad(t, 2, constant_values=128))
        tiles.append(np.hstack(row))
    a = np.vstack(tiles)
    Image.fromarray(a).resize((a.shape[1] * scale, a.shape[0] * scale), Image.NEAREST).save(path)


if __name__ == '__main__':
    preview('/tmp/set.png')
