"""Loft a closed coat and brush tapered locks along the smooth skin."""
from bisect import bisect_right
from math import tau

import geometry as g
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree


def local(p):
    return p


def profile(keys, t):
    """Cubic interpolation with slopes measured in metres between stations."""
    j = 1
    while j < len(keys)-1 and keys[j][0] < t:
        j += 1
    a, b = keys[j-1], keys[j]
    l, r = keys[max(0, j-2)], keys[min(len(keys)-1, j+1)]
    d = b[0]-a[0]
    u = (t-a[0])/d
    k = u*u*(3-2*u)
    return tuple(a[i]*(1-k) + b[i]*k
                 + d*u*(1-u)*((1-u)*(b[i]-l[i])/(b[0]-l[0])
                               - u*(r[i]-a[i])/(r[0]-a[0]))
                 for i in range(1, len(a)))


def rings(mat, rows, reverse=False, caps=True, *, rest=local):
    """Join rings with shared normals, also around the circumferential seam."""
    n = len(rows[0])
    pts = [p for row in rows for p in row]
    faces = []
    for start in range(0, len(pts)-n, n):
        for i in range(n):
            a, b = start+i, start+(i+1) % n
            faces.append((a, b, b+n, a+n))
    if caps:
        center = len(pts)
        pts.append(sum(rows[0], V())/n)
        faces.extend((center, (i+1) % n, i) for i in range(n))
        if caps != 'start':
            end = center-n
            pts.append(sum(rows[-1], V())/n)
            faces.extend((center+1, end+i, end+(i+1) % n) for i in range(n))
    if reverse:
        faces = [f[::-1] for f in faces]
    g.geom(mat, [rest(p) for p in pts], faces, True)


def skin(mat, keys, section, sides, steps=2, reverse=False, *, rest=local):
    # Spend loops on rapid changes of curvature, e.g. the stop and the hock.
    rows = []
    for i in range(len(keys)-1):
        for k in range(steps):
            t = keys[i][0] + (keys[i+1][0]-keys[i][0])*k/steps
            shape = profile(keys, t)
            rows.append([section(t, shape, tau*j/sides) for j in range(sides)])
    rows.append([section(keys[-1][0], keys[-1][1:], tau*j/sides) for j in range(sides)])
    rings(mat, rows, reverse, rest=rest)
    return rows


def lock(mat, base, mid, tip, normal, width, rise, skew, *, rest=local):
    """A flattened, swept lock with a submerged root and a curled, free tip."""
    across = normal.cross(tip-base).normalized()
    edge = across*width
    root = base.lerp(mid, .30)
    ridge = mid.lerp(tip, .23) + edge*skew
    pts = [base - normal*rise*.64,
           root - edge - normal*rise*.23, root + edge - normal*rise*.17,
           root + normal*rise*.57 + edge*skew,
           ridge - edge*.63 + normal*rise*.17, ridge + edge*.52 + normal*rise*.24,
           ridge + normal*rise, tip + normal*rise*.75 + edge*(1.8*skew)]
    faces = [(0, 2, 1), (0, 3, 2), (0, 1, 3),
             (1, 2, 5, 4), (2, 3, 6, 5), (3, 1, 4, 6),
             (4, 5, 7), (5, 6, 7), (6, 4, 7)]
    g.geom(mat, [rest(p) for p in pts], faces, True)


def groom(rows, rng, count, comb, reverse=False, *, coat, rest=local):
    """Scatter by skin area. Follow the actual loft over the shoulder and hip.

    Resolve each comb stroke into the two local mesh directions. Sampling
    the skin again along the stroke keeps hair out of the joint interiors.
    """
    n = len(rows[0])
    cells, weights = [], []
    total = 0.
    for j, (a, b) in enumerate(zip(rows, rows[1:])):
        for i in range(n):
            h = (i+1) % n
            u = ((a[h]-a[i]) + (b[h]-b[i]))*.5
            v = ((b[i]-a[i]) + (b[h]-a[h]))*.5
            area = u.cross(v)
            total += area.length
            cells.append((i, j, u, v, (-area if reverse else area).normalized()))
            weights.append(total)

    def sample(x, y):
        x %= n
        y = min(len(rows)-1.001, max(0., y))
        i, j = int(x), int(y)
        h = (i+1) % n
        return rows[j][i].lerp(rows[j][h], x-i).lerp(
            rows[j+1][i].lerp(rows[j+1][h], x-i), y-j)

    # A few thinner, parted tips break up the broad clumps of soaked guard hair.
    for _ in range(count):
        for attempt in range(60):
            i, j, u, v, normal = cells[bisect_right(weights, rng.random()*total)]
            x, y = i+rng.random(), j+rng.random()
            p = sample(x, y)
            stroke = comb(p, normal)
            if stroke is None:
                continue
            flow, length, color = stroke
            tangent = flow - normal*flow.dot(normal)
            if tangent.length < .13:
                continue
            tangent.normalize()
            tangent += normal.cross(tangent)*rng.uniform(-.24, .24)
            scale = length*rng.uniform(.65, 1.19)
            area = u.cross(v)
            du = tangent.cross(v).dot(area)/area.length_squared*scale
            dv = u.cross(tangent).dot(area)/area.length_squared*scale
            if abs(du) > n*.21 or not .1 < y+dv < len(rows)-1.1:
                continue
            mid = sample(x+du*.5, y+dv*.5)
            tip = sample(x+du, y+dv)
            if not .63*scale < (tip-p).length < 1.45*scale:
                continue
            width = scale*rng.uniform(.013, .058)
            lift = scale*rng.uniform(.042, .101)
            bend = rng.uniform(-.56, .56)
            lock(coat[color], p, mid, tip, normal, width, lift, bend, rest=rest)
            if rng.random() < .37:
                d = normal.cross(tangent)*width*rng.choice((-.74, .74))
                lock(coat[max(0, color-1)], p+d, mid+d, tip+d*1.6,
                      normal, width*.42, lift*.96, -.72*bend, rest=rest)
            break


def surface(rows):
    """Fit soft features to the tessellated skin, including the jowl folds."""
    n = len(rows[0])
    pts = [p for row in rows for p in row]
    faces = []
    for k in range(0, len(pts)-n, n):
        for i in range(n):
            a, b = k+i, k+(i+1) % n
            faces.append((a, b, b+n, a+n))
    faces.extend((tuple(reversed(range(n))), tuple(range(len(pts)-n, len(pts)))))
    return BVHTree.FromPolygons(pts, faces)


def front(skin, x, y, raise_by=0.):
    p = skin.ray_cast((x, y, -1.6), (0, 0, 1))[0]
    if p is None:
        raise ValueError(f"Facial detail outside the loft at {x}, {y}")
    p.z -= raise_by
    return p
