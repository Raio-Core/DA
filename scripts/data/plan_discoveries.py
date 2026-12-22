#!/usr/bin/env python3
"""Puts the hand-written places in Data/World/discoveries_source.json on the real map and writes
Content/DarkAge/Data/Discoveries.json, which the game reads (Source/DAExploration).

  python3 scripts/editor/gen_heightmap.py      (only if Saved/Terrain/sundered_reach.r16 is missing or old)
  python3 scripts/data/plan_discoveries.py [--check]

Re-run after the terrain, the settlements or the source file change. Same input, same output.
Riddles are filled in from the final positions, so they are always true. World +X is north and +Y is east, as on the
in-game map. --check writes nothing and fails if the written file is out of date or breaks a rule.

Optional inputs, used when present:
  Data/World/sundered_reach_landmarks.json   {"landmarks": [{"discovery": "Disc_SunkenChapel", "x", "y", "radius"}, ...]}
                                             A place somebody has already built: it goes exactly there.
  Data/World/sundered_reach_water.json       {"bodies": [...]}. Nothing is placed in or beside water.
  Data/World/start_town_exclusions.json      Circles (x, y, radius) nothing is placed in.
"""
import array
import json
import math
import os
import random
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
WORLD = os.path.join(ROOT, 'Data', 'World')
OUT = os.path.join(ROOT, 'Content', 'DarkAge', 'Data', 'Discoveries.json')
R16 = os.path.join(ROOT, 'Saved', 'Terrain', 'sundered_reach.r16')
SEED = 53
N, SCALE_XY, SCALE_Z = 1009, 800.0, 200.0
HALF = (N - 1) * SCALE_XY / 2.0
PACE = 75.0            # cm
SITE_CLEAR = 30000.0   # from a settlement centre
SPACING = 32000.0      # between two open places
MARGIN = 14            # quads kept free at the map edge
DIRS = ['north', 'north by north-east', 'north-east', 'east by north-east', 'east', 'east by south-east', 'south-east',
        'south by south-east', 'south', 'south by south-west', 'south-west', 'west by south-west', 'west',
        'west by north-west', 'north-west', 'north by north-west']


def load(name, default=None):
    path = os.path.join(WORLD, name)
    if not os.path.exists(path):
        return default
    with open(path, encoding='utf-8') as f:
        return json.load(f)


class Terrain:
    def __init__(self):
        if not os.path.exists(R16):
            sys.exit('No heightmap: run python3 scripts/editor/gen_heightmap.py first.')
        self.data = array.array('H')
        with open(R16, 'rb') as f:
            self.data.fromfile(f, N * N)
        if sys.byteorder == 'big':
            self.data.byteswap()

    def z(self, i, j):
        return (self.data[j * N + i] - 32768) * SCALE_Z / 128.0

    def at(self, x, y):
        fi, fj = (x + HALF) / SCALE_XY, (y + HALF) / SCALE_XY
        i, j = max(0, min(N - 2, int(fi))), max(0, min(N - 2, int(fj)))
        a, b = fi - i, fj - j
        return ((self.z(i, j) * (1 - a) + self.z(i + 1, j) * a) * (1 - b)
                + (self.z(i, j + 1) * (1 - a) + self.z(i + 1, j + 1) * a) * b)

    def slope(self, i, j, r=2):
        return math.hypot(self.z(i + r, j) - self.z(i - r, j), self.z(i, j + r) - self.z(i, j - r)) / (2 * r * SCALE_XY)

    def ring_mean(self, i, j, r):
        return sum(self.z(i + a, j + b) for a, b in ((r, 0), (-r, 0), (0, r), (0, -r), (r, r), (-r, r), (r, -r), (-r, -r))) / 8.0


def xy(i, j):
    return -HALF + i * SCALE_XY, -HALF + j * SCALE_XY


def direction(ax, ay, bx, by):
    return DIRS[int(round(math.degrees(math.atan2(by - ay, bx - ax)) / 22.5)) % 16]


def seg_dist(px, py, a, b):
    dx, dy = b[0] - a[0], b[1] - a[1]
    t = max(0.0, min(1.0, ((px - a[0]) * dx + (py - a[1]) * dy) / max(1.0, dx * dx + dy * dy)))
    return math.hypot(px - a[0] - t * dx, py - a[1] - t * dy)


def circles(raw):
    """Accepts a list, or an object holding lists, of things with x, y and radius."""
    found = []
    if isinstance(raw, dict):
        if {'x', 'y', 'radius'} <= set(raw):
            return [(float(raw['x']), float(raw['y']), float(raw['radius']))]
        raw = list(raw.values())
    if isinstance(raw, list):
        for item in raw:
            if isinstance(item, (dict, list)):
                found += circles(item)
    return found


class Water:
    """Lakes, rivers and pans. The sea needs no entry: it is simply ground below zero."""
    BANK = 2500.0

    def __init__(self, bodies):
        self.shores = [b['shore'] for b in bodies if b.get('shore')]
        self.rivers = [b['points'] for b in bodies if b.get('points')]
        self.pans = [b for b in bodies if b.get('kind') == 'pan']

    def covers(self, x, y):
        for shore in self.shores:
            inside = False
            for (ax, ay), (bx, by) in zip(shore, shore[1:] + shore[:1]):
                if seg_dist(x, y, (ax, ay), (bx, by)) < self.BANK:
                    return True
                if (ay > y) != (by > y) and x < (bx - ax) * (y - ay) / (by - ay) + ax:
                    inside = not inside
            if inside:
                return True
        if any(seg_dist(x, y, a, b) < max(a[3], b[3]) + self.BANK for pts in self.rivers for a, b in zip(pts, pts[1:])):
            return True
        return any(abs(x - p['x']) < p['rx'] + self.BANK and abs(y - p['y']) < p['ry'] + self.BANK for p in self.pans)


class Planner:
    def __init__(self):
        self.rng = random.Random(SEED)
        self.t = Terrain()
        self.source = load('discoveries_source.json')
        sites = load('sundered_reach_sites.json')
        self.sites = sites['sites']
        self.site_pos = {s['id']: (s['x'], s['y']) for s in self.sites}
        self.roads = [(self.site_pos[r['from']], self.site_pos[r['to']]) for r in sites['roads']]
        self.keep_out = circles(load('start_town_exclusions.json', []))
        self.fixed = {l['discovery']: l for l in load('sundered_reach_landmarks.json', {}).get('landmarks', [])
                      if l.get('discovery')}
        self.water = Water(load('sundered_reach_water.json', {}).get('bodies', []))
        self.pos = {}
        self.cands = []
        for j in range(MARGIN, N - MARGIN, 3):
            for i in range(MARGIN, N - MARGIN, 3):
                z = self.t.z(i, j)
                if not 300 < z < 26000:
                    continue
                slope = self.t.slope(i, j)
                if slope > 0.22:
                    continue
                x, y = xy(i, j)
                if any(math.hypot(x - a, y - b) < r + 3000 for a, b, r in self.keep_out):
                    continue
                near = min(math.hypot(x - a, y - b) for a, b in self.site_pos.values())
                if near < SITE_CLEAR or near > 130000:
                    continue
                self.cands.append(dict(x=x, y=y, z=z, slope=slope, near=near,
                                       rise=z - self.t.ring_mean(i, j, 14), knoll=z - self.t.ring_mean(i, j, 5)))
        self.rng.shuffle(self.cands)

    def free(self, x, y, spacing=SPACING):
        return all(math.hypot(x - a, y - b) >= spacing for a, b in self.pos.values())

    def spread(self, x, y):
        """How far from everything placed so far, capped: pushes places apart across the whole map."""
        return min([90000.0] + [math.hypot(x - a, y - b) for a, b in self.pos.values()])

    def best(self, score, spacing=SPACING):
        """The best free candidate; a shared nudge for being far from other places spreads them over the map."""
        pick, top = None, None
        for c in self.cands:
            if not self.free(c['x'], c['y'], spacing):
                continue
            s = score(c)
            if s is None:
                continue
            s += self.spread(c['x'], c['y']) / 90000.0
            if (top is None or s > top) and not self.water.covers(c['x'], c['y']):
                pick, top = c, s
        return pick

    def score_for(self, ground):
        clan = [(s['x'], s['y']) for s in self.sites if s.get('faction') == 'Faction_Wyrdkin']
        first = next(s for s in self.sites if s['kind'] == 'city')
        if ground == 'high':
            return lambda c: c['rise'] / 1500.0 if c['rise'] > 500 else None
        if ground == 'rise':
            return lambda c: min(c['knoll'], 800) / 1000.0 - c['slope'] * 3 if c['knoll'] > 40 else None
        if ground == 'low':
            return lambda c: -c['rise'] / 1500.0 - c['slope'] * 4 if c['rise'] < 0 and c['slope'] < 0.09 else None
        if ground == 'clan':
            def clan_score(c):
                d = min(math.hypot(c['x'] - a, c['y'] - b) for a, b in clan)
                return 0.6 - d / 200000.0 - c['slope'] if d < 110000 else None
            return clan_score
        if ground == 'road':
            def road_score(c):
                d = min(seg_dist(c['x'], c['y'], a, b) for a, b in self.roads)
                return 0.5 - d / 20000.0 if 1500 < d < 9000 and c['slope'] < 0.12 else None
            return road_score
        if ground == 'start':
            return lambda c: -math.hypot(c['x'] - first['x'], c['y'] - first['y']) / 8000.0
        raise SystemExit('Unknown Ground "%s"' % ground)

    def place_row(self, ids):
        """The King's Row: a line of mounds along high ground, 130 m apart."""
        best, top = None, None
        for c in self.cands[::3]:
            if c['rise'] < 200 or not self.free(c['x'], c['y']):
                continue
            for step in range(8):
                ang = math.pi * step / 8
                pts = [(c['x'] + math.cos(ang) * 13000 * k, c['y'] + math.sin(ang) * 13000 * k) for k in range(len(ids))]
                if any(abs(x) > HALF - 12000 or abs(y) > HALF - 12000 for x, y in pts):
                    continue
                if any(math.hypot(x - a, y - b) < SITE_CLEAR for x, y in pts for a, b in self.site_pos.values()):
                    continue
                if any(math.hypot(x - a, y - b) < r + 3000 for x, y in pts for a, b, r in self.keep_out):
                    continue
                zs = [self.t.at(x, y) for x, y in pts]
                if min(zs) < 300 or max(abs(a - b) for a, b in zip(zs, zs[1:])) > 1600:
                    continue
                side = 9000
                over = sum(z - (self.t.at(x - math.sin(ang) * side, y + math.cos(ang) * side)
                                + self.t.at(x + math.sin(ang) * side, y - math.cos(ang) * side)) / 2 for z, (x, y) in zip(zs, pts))
                if (top is None or over > top) and not any(self.water.covers(x, y) for x, y in pts):
                    best, top = pts, over
        if best is None:
            raise SystemExit('No ridge long enough for the King\'s Row')
        for ident, p in zip(ids, best):
            self.pos[ident] = p

    def place_hidden(self, place):
        ax, ay = self.pos[place['By']]
        for attempt in range(4000):
            ang, dist = self.rng.uniform(0, 2 * math.pi), self.rng.uniform(15000, 36000)
            x, y = ax + math.cos(ang) * dist, ay + math.sin(ang) * dist
            i, j = int((x + HALF) / SCALE_XY), int((y + HALF) / SCALE_XY)
            if not (MARGIN < i < N - MARGIN and MARGIN < j < N - MARGIN) or self.t.at(x, y) < 200 or self.t.slope(i, j) > 0.25:
                continue
            if any(math.hypot(x - a, y - b) < r for a, b, r in self.keep_out):
                continue
            if any(math.hypot(x - a, y - b) < 9000 for a, b in self.site_pos.values()):
                continue
            if self.free(x, y, 7000) and not self.water.covers(x, y):
                self.pos[place['Id']] = (x, y)
                return
        raise SystemExit('No room to hide %s near %s' % (place['Id'], place['By']))

    def run(self):
        places = self.source['Places']
        for p in places:
            if p['Id'] in self.fixed:
                self.pos[p['Id']] = (float(self.fixed[p['Id']]['x']), float(self.fixed[p['Id']]['y']))
        row = [p['Id'] for p in places if p['Ground'] == 'ridge' and p['Id'] not in self.pos]
        if row:
            self.place_row(row)
        # Fussiest ground first, then round-robin through the rest so no collection hogs one corner of the map.
        order = {'start': 0, 'clan': 1, 'high': 2, 'low': 3, 'rise': 4, 'road': 5}
        for p in sorted((p for p in places if p['Ground'] in order), key=lambda p: order[p['Ground']]):
            if p['Id'] in self.pos:
                continue
            score = self.score_for(p['Ground'])
            # Closer together only if the map has run out of the right ground.
            c = next(filter(None, (self.best(score, gap) for gap in (SPACING, SPACING * 0.75, SPACING * 0.5))), None)
            if c is None:
                raise SystemExit('Nowhere to put %s (%s ground)' % (p['Id'], p['Ground']))
            self.pos[p['Id']] = (c['x'], c['y'])
        for p in places:
            if p['Ground'] == 'hidden' and p['Id'] not in self.pos:
                self.place_hidden(p)
        return self.write_out(places)

    def write_out(self, places):
        names = {p['Id']: p['Name'] for p in places}
        kept = {'Id', 'Name', 'Kind', 'Set', 'Sight', 'Lore', 'Finds', 'Leads', 'RevealMetres'}
        out = []
        for p in places:
            x, y = (round(v) for v in self.pos[p['Id']])
            row = {k: v for k, v in p.items() if k in kept}
            row.update(X=x, Y=y, Z=round(self.t.at(x, y)))
            hidden = p['Ground'] == 'hidden'
            built = self.fixed.get(p['Id'], {})
            row['FindMetres'] = 25 if hidden else max(45, min(120, round(float(built.get('radius', 0)) / 100)))
            row.update(bHidden=hidden, bNeedsLead=bool(p.get('NeedsLead')), bDig=bool(p.get('Dig')),
                       bBuilt=bool(built))
            if p.get('Riddle'):
                ax, ay = self.pos[p['By']]
                paces = int(round(math.hypot(x - ax, y - ay) / PACE / 10.0)) * 10
                anchor = names[p['By']]
                row['Riddle'] = p['Riddle'].format(paces=paces, dir=direction(ax, ay, x, y),
                                                   anchor='the ' + anchor[4:] if anchor.startswith('The ') else anchor)
            out.append(row)
        return {'_comment': 'Generated by scripts/data/plan_discoveries.py from Data/World/discoveries_source.json. Do not edit.',
                'Map': self.source['Map'], 'Sets': self.source['Sets'], 'Places': out}


def problems(doc):
    """Rules the game relies on (FDADiscoveryCatalog::Build checks the same ones in Unreal)."""
    bad = []
    items, gear = set(), set()
    for name in ('Items.json', 'ItemsExploration.json'):
        with open(os.path.join(ROOT, 'Content', 'DarkAge', 'Data', name), encoding='utf-8') as f:
            rows = json.load(f)
        items |= {i['Id'] for i in rows}
        gear |= {i['Id'] for i in rows if i.get('EquipSlot') or any(t.startswith('Item.Gear') for t in i['Tags'])}
    with open(os.path.join(ROOT, 'Source', 'DAGameplay', 'Private', 'Items', 'DAItemPresets.cpp'), encoding='utf-8') as f:
        presets = f.read()
    gear |= set(re.findall(r'TEXT\("(Item_\w+)"\)[^\n]*Item_(?:Gear|Ammo)', presets))
    ids = [p['Id'] for p in doc['Places']]
    sets = {s['Id'] for s in doc['Sets']}
    if len(ids) != len(set(ids)):
        bad.append('a place is listed twice')
    led = set()
    for thing in doc['Places'] + doc['Sets']:
        led |= set(thing.get('Leads', []))
        for find in thing.get('Finds', []) + thing.get('Rewards', []):
            if find['Item'] not in items and '"%s"' % find['Item'] not in presets:
                bad.append('%s gives %s, which is not an item' % (thing['Id'], find['Item']))
            if find['Item'] in gear:
                bad.append('%s gives %s: finished weapons and armour are only ever made by crafters' % (thing['Id'], find['Item']))
    for lead in led:
        if lead not in ids:
            bad.append('a lead points at %s, which does not exist' % lead)
    for p in doc['Places']:
        if p['Set'] not in sets:
            bad.append('%s is in unknown collection %s' % (p['Id'], p['Set']))
        if p['bHidden'] and (p['Id'] not in led or not p.get('Riddle')):
            bad.append('%s is hidden but nothing leads to it' % p['Id'])
        if '{' in p.get('Riddle', ''):
            bad.append('%s has an unfilled riddle' % p['Id'])
    # Every place must be reachable: walk the leads from the open places, finishing collections as they fill up.
    known = {p['Id'] for p in doc['Places'] if not p['bNeedsLead']}
    grew = True
    while grew:
        before = len(known)
        for p in doc['Places']:
            if p['Id'] in known:
                known |= set(p.get('Leads', []))
        for s in doc['Sets']:
            if all(p['Id'] in known for p in doc['Places'] if p['Set'] == s['Id']):
                known |= set(s.get('Leads', []))
        grew = len(known) > before
    bad += ['%s can never be reached' % i for i in ids if i not in known]
    return bad


def main():
    doc = Planner().run()
    bad = problems(doc)
    for line in bad:
        print('ERROR', line)
    if bad:
        return 1
    text = json.dumps(doc, indent=1, ensure_ascii=False) + '\n'
    if '--check' in sys.argv[1:]:
        with open(OUT, encoding='utf-8') as f:
            if f.read() != text:
                print('ERROR Discoveries.json is out of date: run scripts/data/plan_discoveries.py')
                return 1
        print('Discoveries.json is up to date.')
        return 0
    with open(OUT, 'w', encoding='utf-8', newline='\n') as f:
        f.write(text)
    print('wrote %d places in %d collections' % (len(doc['Places']), len(doc['Sets'])))
    return 0


if __name__ == '__main__':
    sys.exit(main())
