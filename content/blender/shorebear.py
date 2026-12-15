"""Adult coastal brown bear. Rest space is in metres, Y up, nose towards -Z.

The six pieces have their own closed skins. Leave the buried ends of the
neck, scapulae and thighs in place when posing the animal.
"""
from bisect import bisect_right
from math import cos, exp, pi, sin, sqrt, tau
from random import Random

import geometry as g
from shore_jaw import split_jaw
from mathutils import Vector as V
from mathutils.bvhtree import BVHTree


# Dark wet undercoat through to the straw-coloured ends on the withers.
_COAT = tuple((17, c) for c in (
    '211c19', '302722', '402f26', '4c372a', '594030', '634b37',
    '735842', '80674f', '947961'))
_HIDE = (22, '271e1b')
_LIP = (22, '1c1716')
_NOSE = (22, '272524')
_FOLD = (22, '393230')
_DEEP = (22, '100e0e')


def _rest(p):
    # The combined trunk, neck and limb volume is 17 mm ahead of the
    # sculpting origin. Place its ground projection at the actor root.
    return (p.x, p.y, p.z+.017)


def _bell(x):
    return exp(-x*x)


def _profile(keys, t):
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


def _rings(mat, rows, reverse=False, caps=True):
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
    g.geom(mat, [_rest(p) for p in pts], faces, True)


def _skin(mat, keys, section, sides, steps=2, reverse=False):
    # Spend loops on rapid changes of curvature, e.g. the stop and the hock.
    rows = []
    for i in range(len(keys)-1):
        for k in range(steps):
            t = keys[i][0] + (keys[i+1][0]-keys[i][0])*k/steps
            shape = _profile(keys, t)
            rows.append([section(t, shape, tau*j/sides) for j in range(sides)])
    rows.append([section(keys[-1][0], keys[-1][1:], tau*j/sides) for j in range(sides)])
    _rings(mat, rows, reverse)
    return rows


def _lock(mat, base, mid, tip, normal, width, rise, skew):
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
    g.geom(mat, [_rest(p) for p in pts], faces, True)


def _groom(rows, rng, count, comb, reverse=False):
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
            _lock(_COAT[color], p, mid, tip, normal, width, lift, bend)
            if rng.random() < .37:
                d = normal.cross(tangent)*width*rng.choice((-.74, .74))
                _lock(_COAT[max(0, color-1)], p+d, mid+d, tip+d*1.6,
                      normal, width*.42, lift*.96, -.72*bend)
            break


def _shade(rng, level):
    return max(0, min(len(_COAT)-1, round(level+rng.uniform(-1.13, 1.13))))


def _trunk(rng):
    # Z, brisket/belly, spine, half breadth. The scapular hump stands well
    # ahead of the saddle. The flank tucks up just before the round pelvis.
    keys = [
        (-.866, .731, .943, .099), (-.81, .620, 1.018, .186),
        (-.73, .526, 1.098, .251), (-.64, .469, 1.168, .307),
        (-.545, .441, 1.224, .346), (-.45, .429, 1.250, .365),
        (-.366, .425, 1.241, .373), (-.258, .418, 1.199, .378),
        (-.134, .414, 1.156, .382), (.013, .416, 1.132, .380),
        (.153, .421, 1.121, .371), (.295, .448, 1.124, .349),
        (.412, .475, 1.143, .341), (.536, .479, 1.163, .349),
        (.648, .465, 1.161, .346), (.748, .463, 1.135, .322),
        (.838, .499, 1.084, .279), (.921, .578, 1.004, .208),
        (.977, .665, .921, .128), (1.004, .746, .855, .054),
        (1.009, .782, .818, .019)]

    def section(z, dims, a):
        low, high, width = dims
        c, s = cos(a), sin(a)
        y = (high+low + s*(high-low))*.5
        hump = _bell((z+.46)/.28)
        # Two rolls of scapular muscle, a softer shelf over the hip, and
        # an abdominal fold disappearing into the front of the stifle.
        w = width*(1-.043*s-.23*hump*max(s, 0)**2)
        w += .021*hump*_bell((s-.41)/.30)
        w += .013*_bell((z-.62)/.25)*_bell((s-.39)/.34)
        w -= .016*_bell((z-.38-.12*s)/.073)*_bell((s+.24)/.48)
        w -= .014*_bell((z+.25+.21*s)/.094)*_bell((s-.02)/.53)
        ripple = .0044*sin(17*a+10*z+1.4*sin(6*a-13*z)) + .0027*sin(23*a-19*z)
        ripple *= min(1., width*4)
        y += s*ripple - .010*_bell(c/.18)*max(s, 0)**4*(1-hump)
        return V((c*(w+ripple), y, z))

    def comb(p, n):
        x, y, z = p
        if z < -.66 and y > .65 or y < .77 and abs(x) > .13 and abs(z) > .345:
            return None
        if n.y < -.65 and abs(x) < .13 and rng.random() < .65:
            return None
        back = max(0., n.y)
        shoulder = _bell((z+.45)/.37)
        drift = .62 + .55*back - .91*_bell((z-.38)/.21)*_bell((y-.58)/.25)
        flow = V((x*.74, -1.04+.59*back, drift))
        length = .079+.031*shoulder+.026*_bell((y-.5)/.14)
        level = 3.4 + 1.62*shoulder + 1.05*back - 1.56*_bell((y-.46)/.17)
        level += .36*sin(z*18+5*y)+.25*sin(32*y+13*z)
        return flow, length, _shade(rng, level)

    rows = _skin(_COAT[3], keys, section, 52)
    _groom(rows, rng, 4060, comb)
    # Short pendant stump nested in the breeches.
    tail = [(.708, 0., 1.006, .010, .011), (.734, 0., 1.014, .043, .037),
            (.786, 0., 1.001, .065, .057), (.844, 0., .973, .074, .062),
            (.905, 0., .923, .049, .037)]
    rows = _skin(_COAT[2], tail, _horizontal, 16, reverse=True)
    _groom(rows, rng, 32, lambda p, n: (V((.08, -1, .28)), .042, _shade(rng, 3)),
           reverse=True)


def _horizontal(y, dims, a):
    x, z, w, d = dims
    return V((x+w*cos(a), y, z+d*sin(a)))


# Height, lateral offset, Z, transverse and sagittal radii. The lower loops
# continue over the instep, so there is no separate ankle or paw joint seam.
_FORE = (
    (.011, .211, -.562, .078, .086), (.022, .211, -.565, .103, .111),
    (.051, .211, -.568, .114, .126), (.085, .211, -.562, .106, .119),
    (.133, .211, -.543, .092, .097), (.179, .211, -.530, .086, .088),
    (.219, .214, -.514, .089, .097), (.283, .220, -.496, .097, .107),
    (.375, .223, -.461, .112, .130), (.465, .222, -.421, .125, .149),
    (.532, .216, -.397, .127, .157), (.588, .215, -.405, .136, .176),
    (.686, .213, -.448, .158, .217), (.795, .209, -.482, .173, .249),
    (.875, .204, -.481, .167, .244), (.969, .191, -.455, .147, .203),
    (1.047, .174, -.421, .111, .151), (1.112, .136, -.395, .067, .088),
    (1.145, .115, -.393, .028, .037))

_HIND = (
    (.011, .206, .601, .076, .127), (.022, .206, .600, .098, .148),
    (.052, .206, .598, .105, .162), (.087, .207, .610, .101, .146),
    (.135, .207, .642, .087, .112), (.178, .207, .667, .078, .092),
    (.230, .207, .681, .083, .090), (.268, .207, .677, .088, .093),
    (.331, .211, .634, .097, .119), (.402, .213, .580, .112, .154),
    (.494, .211, .527, .133, .190), (.552, .209, .509, .144, .213),
    (.627, .209, .527, .157, .245), (.714, .210, .561, .174, .273),
    (.802, .202, .588, .182, .279), (.882, .192, .600, .174, .252),
    (.965, .180, .608, .152, .212), (1.037, .155, .601, .114, .161),
    (1.091, .132, .590, .061, .094), (1.112, .111, .578, .025, .036))


def _leg(rng, side, front):
    def section(y, dims, a):
        x, z, w, d = dims
        c, s = cos(a), sin(a)
        if front:
            # Caudal triceps, deltoid and the ridge from elbow to carpus.
            h = .019*_bell((y-.725)/.194)*_bell((s-.37+1.5*(y-.72))/.39)
            h += .014*_bell((y-.847)/.159)*_bell((s+.63)/.34)
            h -= .011*_bell((y-.80)/.177)*_bell((s+.18+1.9*(y-.8))/.19)
            h += .009*_bell((y-.409)/.101)*_bell((s+.43)/.37)
            h += .012*_bell((y-.545)/.053)*max(s, 0)**4
        else:
            # Broad biceps femoris, forward sweep of the knee and the
            # hollow between the Achilles tendon and the lower tibia.
            h = .022*_bell((y-.803)/.185)*_bell((s-.21)/.58)
            h += .015*_bell((y-.589)/.15)*_bell((s+.68)/.36)
            h -= .013*_bell((y-.646)/.205)*_bell((s+.22-1.7*(y-.68))/.16)
            h += .012*_bell((y-.405)/.103)*_bell((s-.47)/.39)
            h -= .010*_bell((y-.313)/.066)*_bell((s-.59)/.24)
        h *= .48+.52*c
        grain = .0028*sin(11*a+8*y+.68*sin(19*y+side))+.0019*sin(8*a-21*y)
        h += grain*min(1., y*6)
        toe_in = .074*_bell((y-.06)/.14)
        return V((side*(x+(w+h)*c+toe_in*d*s), y, z+(d+h)*s-toe_in*w*c))

    def comb(p, n):
        x, y, z = p
        if y < .095 or (y > .47 and (abs(x) < .26 or n.x*side < .02)):
            return None
        elbow = _bell((y-.62)/.22)
        flow = V((.08*side, -1, (.16 if front else -.31)+.41*elbow+.21*n.z))
        length = .049+.052*elbow+.019*max(0., n.z)
        level = 1.27+2.53*min(1., y/.76) + (.85 if front else .22)*elbow
        return flow, length, _shade(rng, level)

    rows = _skin(_COAT[2], _FORE if front else _HIND, section, 26, reverse=side>0)
    _groom(rows, rng, 462 if front else 489, comb, reverse=side>0)
    _paw(rng, side, front)


def _paw(rng, side, front):
    # Local u increases from the thumb to the outer toe on either foot.
    def at(u, y, v):
        return V((side*((.211 if front else .206)+u+.074*v),
                  y, (-.532 if front else .634)+v-.074*u))

    def pad(u, v, width, depth, lobes, n):
        # Flattened load-bearing centre with a rolled, scalloped leather edge.
        rows = []
        for y, r in ((0., .71), (.003, .91), (.010, 1.), (.019, .98), (.032, .78)):
            row = []
            for k in range(n):
                a = tau*k/n
                c, s = cos(a), sin(a)
                l = 1.+.042*sin(3*a+.6)+.021*cos(5*a)
                if lobes:
                    l += .086*cos(5*a+.41)*max(0., -s) - .21*max(s, 0)**14
                row.append(at(u+width*r*c*l*(1-.12*s), y, v+depth*r*s*l))
            rows.append(row)
        _rings(_HIDE, rows, side>0)

    pad(0., -.049 if front else -.065, .096 if front else .090,
        .062 if front else .073, True, 26)
    if front:
        pad(.019, .038, .052, .035, False, 15)
    else:
        pad(.002, .062, .064, .079, False, 20)

    for index in range(5):
        # The short first digit sits well back. Digits three and four
        # carry the most weight and the longest excavating claws.
        u = (index-2)*(.045 if front else .042)
        v = (-.106, -.133, -.145, -.142, -.122)[index] - (0. if front else .021)
        size = (.81, .94, 1., .99, .91)[index]*(1. if front else .95)
        spread = (index-2)*.087
        pad(u, v, size*.0218, .032*size, False, 10)

        def digit(dx, y, fwd):
            return at(u+dx+spread*fwd, y*size, v-fwd+spread*dx)

        rows = []
        for y, back, w, d in ((.009, 0., .018, .026), (.018, 0., .024, .039),
                              (.038, .004, .028, .047), (.062, .011, .027, .046),
                              (.080, .019, .023, .041), (.094, .027, .015, .024),
                              (.098, .033, .007, .012)):
            rows.append([digit(size*w*cos(a), y, size*(d*sin(a)-back))
                         for a in (tau*k/12 for k in range(12))])
        _rings(_COAT[1], rows, side<0)
        # Low hair over each knuckle, parting around the claw sheath.
        for j in range(7):
            a = (j-3)*.31+rng.uniform(-.13, .13)
            root = digit(.014*size*sin(a), .089, -.017)
            mid = digit(.022*size*sin(a), .079, .012*size*cos(a))
            tip = digit(.027*size*sin(a), .057, .039*size*cos(a))
            _lock(_COAT[rng.choice((1, 2, 2, 3))], root, mid, tip,
                  V((side*.51*sin(a), .78, -.55)).normalized(), .0046, .0054, sin(a)*.27)

        # Swept, laterally compressed horn. The nail tip curves downwards
        # and inwards, with a stronger dorsal ridge on the long foreclaws.
        length = (.063 if front else .040)*size*rng.uniform(.94, 1.045)
        rows = []
        for t, y, radius in ((0., .054, .010), (.17, .056, .0125),
                             (.38, .054, .0105), (.62, .046, .008),
                             (.84, .031, .005), (1., .012, .0014)):
            row = []
            for k in range(9):
                a = tau*k/9
                dx = radius*size*cos(a)*(.78-.12*sin(a)) - .007*t*t*index/4
                dy = radius*sin(a)*(1.18 if sin(a) > 0 else .81)
                row.append(digit(dx, y+dy, .022*size+length*t+dy*t*.8))
            rows.append(row)
        _rings((22, '796854' if front else '665746'), rows, side>0)


def _surface(rows):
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


def _front(skin, x, y, raise_by=0.):
    p = skin.ray_cast((x, y, -1.6), (0, 0, 1))[0]
    p.z -= raise_by
    return p


def _head(rng):
    # The tall forehead drops into a concave nasal bridge. The jaw hangs
    # below the bridge and flows directly into a heavy, low throat ruff.
    keys = [
        (-1.374, .807, .856, .018), (-1.366, .787, .883, .050),
        (-1.351, .767, .899, .075), (-1.337, .754, .913, .086),
        (-1.322, .735, .923, .092), (-1.296, .722, .932, .095),
        (-1.261, .717, .943, .096), (-1.222, .714, .954, .102),
        (-1.192, .713, .967, .110), (-1.168, .709, .986, .125),
        (-1.144, .704, 1.022, .147), (-1.119, .700, 1.058, .166),
        (-1.082, .692, 1.094, .185), (-1.030, .687, 1.113, .195),
        (-.983, .680, 1.117, .202), (-.928, .662, 1.105, .209),
        (-.864, .635, 1.090, .224), (-.790, .604, 1.087, .252),
        (-.721, .587, 1.102, .273), (-.664, .590, 1.111, .267),
        (-.602, .660, 1.100, .222), (-.536, .746, 1.047, .147),
        (-.508, .809, .988, .094)]

    def section(z, dims, a):
        low, high, width = dims
        c, s = cos(a), sin(a)
        y = (high+low+s*(high-low))*.5
        muzzle = _bell((z+1.3)/.132)
        w = width*(1-.069*s-.08*muzzle*s)
        w += .010*muzzle*_bell((y-.821)/.038)
        w -= .010*muzzle*_bell((y-.787)/.010)
        w += .007*muzzle*_bell((y-.761)/.018)
        w += .016*_bell((z+1.067)/.081)*_bell((y-.872)/.062)
        w -= .009*_bell((z+1.103)/.064)*_bell((y-.927)/.024)
        orbit = _bell((z+1.145)/.038)*_bell((y-.982)/.020)
        arch = _bell((z+1.132)/.050)*_bell((y-1.008)/.018)
        w += .016*arch - .013*orbit
        x = c*w
        y += (.006*arch-.005*orbit)*s
        y -= .008*_bell(x/.042)*_bell((z+1.073)/.090)*max(s, 0)**3
        y += .0022*sin(9*a+26*z)*_bell((z+.885)/.158)
        return V((x, y, z))

    def comb(p, n):
        x, y, z = p
        if z > -.647 or (z > -.743 and abs(x) < .19):
            return None
        if z < -1.31 and y > .825 or .765 < y < .809 and z < -1.12:
            return None
        if ((abs(x)-.093)/.043)**2 + ((y-.982)/.031)**2 < 1 and z < -1.067:
            return None
        if z < -1.145:
            # Short buff muzzle. Hair runs away from the nose leather.
            level = 6.63 - 3.60*_bell((y-.743)/.056) - .9*_bell((z+1.158)/.033)
            return V((x*3., -.27, 1)), .031, _shade(rng, level)
        cheek = _bell((z+1.03)/.119)*_bell((y-.823)/.142)
        length = .053+.046*cheek+.055*_bell((z+.816)/.124)
        flow = V((x*1.53, -.88+.54*max(n.y, 0.), .94))
        level = 4.51+.62*cheek-1.27*_bell((y-.67)/.125)-.86*_bell((y-.99)/.051)
        return flow, length, _shade(rng, level)

    rows = _skin(_COAT[4], keys, section, 64)
    skull = _surface(rows)
    _groom(rows, rng, 2720, comb)
    _nose(skull)
    for side in (-1, 1):
        _eye(skull, side, rng)
        _muzzle(skull, side, rng)
        _ear(side, rng)


def _eye(skull, side, rng):
    # Project the entire palpebral aperture into the socket. The limbus,
    # iris and wet margins all lie on the same slightly convex cornea.
    def point(x, y, depth):
        return _front(skull, side*(.093+x), .982+y+.115*x, depth)

    def lens(x, y):
        return .0043+.0051*(1-(x/.019)**2-(y/.0138)**2)

    def contour(a):
        c, s = cos(a), sin(a)
        return .0188*c, (.0098 if s > 0 else .0087)*s*(1-.26*c*c)

    angles = [tau*i/28 for i in range(28)]
    rows = []
    # Share edges between colours, from the pupil out to the tear line.
    for r in (.16, .41, .66, .83, 1., 1.34, 1.67, 2.):
        row = []
        for a in angles:
            x = -.002+.0078*min(r, 1.)*cos(a)
            y = .0082*min(r, 1.)*sin(a)
            if r > 1:
                u, v = contour(a)
                x, y = x+(u-x)*(r-1), y+(v-y)*(r-1)
            row.append(point(x, y, lens(x, y)))
        rows.append(row)
    _rings((10, '0e0b09'), rows[:3], side<0, 'start')
    _rings((10, '654027'), rows[2:5], side<0, False)
    _rings((10, '181311'), rows[4:], side<0, False)
    for x, y, r in ((-.002-.0028*side, .0036, .00160), (.0018, .0026, .00044)):
        g.ellipsoid((6, 'd5d9ce'), _rest(point(x, y, lens(x, y))), (r, r*.73, r*.82), 9, 5)

    # Turn the lids out at the wet line and back into the thicker brow.
    rows = [rows[-1]]
    for spread, height, offset in ((.0004, .0011, .0012),
                                   (.002, .002, .0024), (.0043, .004, .0011),
                                   (.006, .005, -.0005), (.011, .010, -.010)):
        row = []
        for a in angles:
            x, y = contour(a)
            upper = max(0., sin(a))
            row.append(point(x+spread*cos(a), y+height*sin(a)*(1+.49*upper),
                             lens(x, y)+offset+.0015*upper))
        rows.append(row)
    _rings(_LIP, rows[:3], side<0, False)
    _rings(_COAT[1], rows[2:], side<0, False)
    for j in range(47):
        a = rng.uniform(-pi, pi)
        c, s = cos(a), sin(a)
        x, y = contour(a)
        x += c*rng.uniform(.005, .012)
        y += s*rng.uniform(.006, .013)
        dx = .014+.009*c
        dy = .014*s+.003
        root = point(x, y, -.0012)
        mid = point(x+dx*.5, y+dy*.5, .002)
        tip = point(x+dx, y+dy, .0002)
        _lock(_COAT[_shade(rng, 4.8 if s > .2 else 3.1)], root, mid, tip,
              V((side*.44, .29, -.85)), rng.uniform(.0014, .0035), .0034, .13*c)


def _nose(skull):
    # Broad, convex rhinarium, widest above the alae and pinched below.
    # The paired nares are depressions in the leather itself.
    rows = []
    for j in range(1, 21):
        phi = pi*j/21
        row = []
        for i in range(60):
            a = tau*i/60
            v = sin(phi)*sin(a)
            x = .078*sin(phi)*cos(a)*(1+.205*v)
            y = .873+.049*v
            z = -1.340-.067*cos(phi)
            if j <= 10:
                u = abs(x)-.038
                f = y-.871-.31*u
                hollow = (u/.021)**2+(f/.012)**2
                z += .014*exp(-hollow) - .0036*_bell((hollow-1.55)/.85)
                z += .0027*_bell(x/.0039)*_bell((y-.850)/.037)
                z += .00053*sin(440*x+sin(207*y))*cos(548*y+153*x)
            row.append(V((x, y, z)))
        rows.append(row)
    _rings(_NOSE, rows)
    nose = _surface(rows)
    for side in (-1, 1):
        rows = []
        for r, lift in ((.20, .0005), (.53, .0008), (.83, .001), (1., .0017),
                        (1.08, .0032), (1.19, .0035), (1.32, .0018), (1.48, -.002)):
            row = []
            for i in range(26):
                a = tau*i/26
                u = .0192*r*cos(a)
                x = side*(.038+u)
                y = .871+.31*u + .0109*r*sin(a)*(1-.39*cos(a))
                row.append(_front(nose, x, y, lift))
            rows.append(row)
        _rings(_DEEP, rows[:4], side<0, 'start')
        _rings(_FOLD, rows[3:], side<0, False)

    # Split upper lip and the short central groove descending from the nose.
    seam = []
    for i in range(13):
        y = .793+i*.0042
        p = _front(skull, 0., y)
        if y >= .826:
            p.z = min(p.z, _front(nose, 0., y).z)
        seam.append(_rest(p))
    g.strand(_LIP, seam, [.0031-.0019*i/12 for i in range(13)], 7)


def _muzzle(skull, side, rng):
    # Move around the front of the lip, then along the mandible. Projecting
    # from the outside keeps the mouth line seated in the curled upper lip.
    mouth = []
    for i in range(19):
        a = pi*.5*i/18
        outward = V((side*sin(a), 0, -cos(a)))
        p = V((0., .794-.010*sin(a)**2, -1.272))
        mouth.append(skull.ray_cast(p+outward*.32, -outward)[0])
    for i in range(1, 18):
        t = i/17
        y = .784-.005*sin(pi*t)+.018*t**3
        mouth.append(skull.ray_cast((side*.34, y, -1.272+.159*t), (-side, 0, 0))[0])
    widths = [.0038+.0027*sin(pi*k/35) for k in range(len(mouth))]
    widths[-3:] = [.0042, .0029, .0007]
    g.strand(_LIP, [_rest(p) for p in mouth], widths, 8)
    g.strand(_DEEP, [_rest(p+V((0., .0014, 0.))) for p in mouth],
             [.61*w for w in widths], 6)

    # Staggered whisker beds with a few muted, bowed vibrissae.
    for j in range(3):
        for i in range(7-j):
            z = -1.335+.014*i+.006*j+rng.uniform(-.0024, .0024)
            y = .813+.013*j+.004*sin(.67*i)+rng.uniform(-.0026, .0026)
            p = skull.ray_cast((side*.32, y, z), (-side, 0, 0))[0]
            g.ellipsoid(_COAT[2], _rest(p), (.0016, .0019, .0028), 7, 4)
            if (i+2*j) % 3 == 0:
                delta = V((side*rng.uniform(.038, .061), rng.uniform(-.025, .008),
                           rng.uniform(-.051, -.018)))
                path = [p+delta*t+V((0., -.017*t*t, .011*t*t)) for t in (0., .38, .72, 1.)]
                g.strand(_COAT[7], [_rest(q) for q in path], (.00081, .00063, .00042, .00012), 5)


def _ear(side, rng):
    # A concave pinna, turned slightly out and backed by a domed furred shell.
    angle = .49+.062*side
    outer = V((side*cos(angle), 0., sin(angle)))
    forward = V((side*sin(angle), 0., -cos(angle)))
    base = V((side*.154, 1.089+.002*side, -.968+.006*side))

    def site(a, r, depth):
        c, s = cos(a), sin(a)
        rim = 1+.026*sin(3*a+side)+.018*cos(5*a-.7)
        if side < 0:
            rim -= .081*_bell((a-.82)/.146)
        h = .079*r*s*rim
        u = .064*r*c*rim*(1+.065*s) + .20*h
        return base + outer*u + V((0., h, 0.)) + forward*(depth-.11*h+.004*c*r)

    angles = [i*tau/30 for i in range(30)]
    profile = ((.084, -.012), (.32, -.008), (.52, .002), (.66, .017),
               (.753, .026), (.838, .029), (.937, .025), (1., .014),
               (1.016, .002), (.968, -.011), (.85, -.024), (.64, -.033),
               (.39, -.037), (.157, -.038))
    rows = [[site(a, r, d) for a in angles] for r, d in profile]
    _rings(_COAT[2], rows, side<0)
    cup = [[site(a, r, d+.0014+.0013*sin(3*a)*r) for a in angles]
           for r, d in profile[:4]]
    _rings(_HIDE, cup, side<0, 'start')
    fold = [site(.40+i*.155, .49+.055*sin(i*.36), .006+.005*sin(i*pi/14))
            for i in range(15)]
    g.strand(_COAT[3], [_rest(p) for p in fold],
             [.0012+.0057*sin(i*pi/14) for i in range(15)], 7)
    for i in range(142):
        a = rng.uniform(-.85, pi+.77) % tau
        direction = (site(a, 1., 0.)-base).normalized()
        root = site(a, .77, .024)
        mid = site(a+.037, .947, .023)
        tip = site(a+.071, rng.uniform(1.045, 1.18), .012)
        _lock(_COAT[_shade(rng, 4.31)], root, mid, tip,
              (forward+direction*.42).normalized(), rng.uniform(.00065, .0029),
              rng.uniform(.003, .006), rng.uniform(-.55, .55))
        if i % 4 == 0:
            _lock(_COAT[_shade(rng, 5.9)], site(a, .806, .026), site(a, .61, .016),
                  site(a+.16, .40, .010), forward, .0027, .004, .34)


def build():
    """Append a single bear to geometry's batches without changing the caller's group."""
    rng = Random(61871)
    previous = g.prefix
    try:
        g.set_group('BEAR_body')
        _trunk(rng)
        g.set_group('BEAR_head')
        _head(rng)
        split_jaw()
        for side, suffix in ((-1, 'L'), (1, 'R')):
            for front, pair in ((True, 'F'), (False, 'B')):
                g.set_group('BEAR_'+pair+suffix)
                _leg(rng, side, front)
    finally:
        g.set_group(previous)
