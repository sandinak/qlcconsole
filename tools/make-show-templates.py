#!/usr/bin/env python3
"""
Writes the stages in File > New from Template (all but the classroom one, which
the course keeps): resources/templates/shows/*.qlcc.

    python3 -I tools/make-show-templates.py [--check] [NAME...]

Each stage is described below in feet, as it would be on a paper plot: x from
stage right (the audience's left), y from the back wall toward the house, z up
from the stage deck. The script writes the show file the app opens: lights from
definitions the app ships, hung on the pipes and trusses they are drawn on,
patched one after the other, in groups, with stage targets and the stock
colours and levels. No universe has an output, so a template can never send
anything until someone patches it.

--check writes nothing and fails if a committed file differs from what this
script makes. AppViews_Test::everyTemplateOpensSafeAndComplete opens every one
in the app and checks it.
"""

import math
import os
import sys
import xml.etree.ElementTree as ET

TOP = os.path.join(os.path.dirname(os.path.abspath(__file__)), '..')
OUT = os.path.join(TOP, 'resources', 'templates', 'shows')
FT = 0.3048
NS = 'http://www.qlcplus.org/Workspace'
DEF = '{http://www.qlcplus.org/FixtureDefinition}'

# name -> (manufacturer, model, mode, file in resources/fixtures)
KINDS = {
    'profile': ('ETC', 'ColorSource Spot', '5-Channel', 'ETC/ETC-ColorSource-Spot.qxf'),
    'profile jr': ('ETC', 'ColorSource Spot jr', '5-Channel', 'ETC/ETC-ColorSource-Spot-jr.qxf'),
    'cyc': ('ETC', 'ColorSource CYC', '5-Channel', 'ETC/ETC-ColorSource-CYC.qxf'),
    'fresnel': ('American DJ', 'Encore FR50z', '1-Channel', 'American_DJ/American-DJ-Encore-FR50z.qxf'),
    'par': ('American DJ', '12P Hex Pearl', '8 Channel', 'American_DJ/American-DJ-12P-Hex.qxf'),
    'bar': ('American DJ', 'Ultra Hex Bar 12', '8 Channel', 'American_DJ/American-DJ-Ultra-Hex-Bar-12.qxf'),
    'pixel bar': ('American DJ', 'Ultra Hex Bar 12', '36 Channel', 'American_DJ/American-DJ-Ultra-Hex-Bar-12.qxf'),
    'strobe': ('American DJ', 'Jolt 300', '8 Channel', 'American_DJ/American-DJ-Jolt-300.qxf'),
    'blinder': ('Elation', 'Cuepix Blinder WW2', '1 Channel', 'Elation/Elation-Cuepix-Blinder-WW2.qxf'),
    'spot': ('Chauvet', 'Rogue R1 Spot', '16 Channel', 'Chauvet/Chauvet-Rogue-R1-Spot.qxf'),
    'wash': ('Chauvet', 'Rogue R2 Wash', '17 Channel', 'Chauvet/Chauvet-Rogue-R2-wash.qxf'),
    'beam': ('American DJ', 'Vizi Beam RXONE', '17-Channel', 'American_DJ/American-DJ-Vizi-Beam-RXONE.qxf'),
    'club spot': ('American DJ', 'Focus Spot 4Z', '18 Channel', 'American_DJ/American-DJ-Focus-Spot-4Z.qxf'),
    'club wash': ('Chauvet', 'Intimidator Wash Zoom 450 IRC', '14 Channel',
                  'Chauvet/Chauvet-Intimidator-Wash-Zoom-450-IRC.qxf'),
}
# What the plot draws, where the definition's type says too little.
LOOKS = {'profile': 'Ellipsoidal', 'profile jr': 'Ellipsoidal', 'cyc': 'CycStrip',
         'fresnel': 'Fresnel', 'par': 'LedPar', 'blinder': 'Strobe', 'strobe': 'Strobe'}
MOVERS = ('spot', 'wash', 'beam', 'club spot', 'club wash')

# The stock palettes: the same names and values as the classroom stage's.
COLOURS = [('White', 'ffffff'), ('Warm White', 'ffc982'), ('Red', 'ff0000'), ('Amber', 'ffb000'),
           ('Yellow', 'ffff00'), ('Green', '00ff00'), ('Cyan', '00ffff'), ('Blue', '0000ff'),
           ('Lavender', 'b48cff'), ('Magenta', 'ff00ff'), ('Flesh', 'ffcdaa')]
LEVELS = [('Full', 255), ('75%', 191), ('Half', 128), ('25%', 64), ('10%', 26), ('Out', 0)]

LAYERS = ['Stage', 'House', 'Scenery', 'Rigging', 'Lights', 'Targets']
CYC, BACKWALL, DRAPE, LEG, BORDER, PROSCENIUM = 0, 1, 2, 3, 4, 8


def mode_of(kind):
    """(channels, heads) of a kind's mode, from the definition the app ships."""
    man, model, mode, path = KINDS[kind]
    root = ET.parse(os.path.join(TOP, 'resources', 'fixtures', path)).getroot()
    assert (root.findtext(DEF + 'Manufacturer'), root.findtext(DEF + 'Model')) == (man, model), path
    for m in root.findall(DEF + 'Mode'):
        if m.get('Name') == mode:
            return len(m.findall(DEF + 'Channel')), max(1, len(m.findall(DEF + 'Head')))
    sys.exit('%s has no mode %s' % (path, mode))


def num(v):
    return '%.3f' % (v + 0.0 if abs(v) > 0.0005 else 0.0)


class Stage:
    """One template. Everything is given in feet and written in metres."""

    def __init__(self, name, title, width, depth, height):
        self.name, self.title = name, title
        self.size = (width, depth, height)
        self.mon = {k: [] for k in ('HouseArea', 'Truss', 'StagePlatform', 'Pipe', 'Tower', 'Scenery', 'StageTarget')}
        self.runs = {}          # name -> (kind, id, point at an offset)
        self.targets = {}
        self.lights = []
        self.groups = []
        self.universes = []
        self.next_address = {}

    def layer(self, name):
        return str(LAYERS.index(name))

    def add(self, tag, name, layer, **attrs):
        i = len(self.mon[tag])
        a = {'ID': str(i), 'Name': name}
        a.update({k: v if isinstance(v, str) else num(v) for k, v in attrs.items()})
        a['LayerId'] = self.layer(layer)
        e = ET.Element(tag, a)
        self.mon[tag].append(e)
        return i

    # ---- the stage
    def deck(self, x, w, front):
        """The stage floor, flat at 0: distances on the plot count from its
        front edge, and a moving head's pan is judged by its outline."""
        return self.platform('Stage Deck', x, 0, w, front, 0, color='#1b1b1f', Locked='true')

    def house(self, name, x, y, w, d, z):
        i = len(self.mon['HouseArea'])
        self.mon['HouseArea'].append(ET.Element('HouseArea', {
            'ID': str(i), 'Name': name, 'Kind': 'Flat', 'X': num(x * FT), 'Y': num(y * FT),
            'W': num(w * FT), 'D': num(d * FT), 'Z': num(z * FT)}))

    def platform(self, name, x, y, w, d, h, color='#26262b', layer='Stage', **more):
        """x, y: its upstage stage-right corner."""
        return self.add('StagePlatform', name, layer, OriginX=x * FT, OriginY=y * FT, Width=w * FT,
                        Depth=d * FT, Height=h * FT, Color=color, **more)

    def scenery(self, name, kind, x, y, w, h, color, **more):
        """x: its middle."""
        lengths = ('Bottom', 'OpeningWidth', 'OpeningHeight', 'Thickness')
        more = {k: v * FT if k in lengths else v for k, v in more.items()}
        self.add('Scenery', name, 'Scenery', Kind=str(kind), OriginX=x * FT, OriginY=y * FT,
                 Width=w * FT, Height=h * FT, Color=color, **more)

    def pipe(self, name, x, y, z, length):
        i = self.add('Pipe', name, 'Rigging', Orientation='1', OriginX=x * FT, OriginY=y * FT, BaseZ=z * FT,
                     Length=length * FT, RunAngle=0.0, Diameter=0.048, Color='#8a8d94')
        self.runs[name] = ('pipe', i, lambda o: (x + o, y, z))

    def boom(self, name, x, y, length):
        i = self.add('Pipe', name, 'Rigging', Orientation='0', OriginX=x * FT, OriginY=y * FT, BaseZ=0.0,
                     Length=length * FT, Diameter=0.048, BaseRadius=0.25, Color='#8a8d94')
        self.runs[name] = ('pipe', i, lambda o: (x, y, o))

    def truss(self, name, x, y, z, length):
        i = self.add('Truss', name, 'Rigging', Type='Horizontal', Profile='Square', Length=length * FT,
                     Width=0.29, OriginX=x * FT, OriginY=y * FT, OriginZ=z * FT, DirX=1.0, DirY=0.0)
        self.runs[name] = ('truss', i, lambda o: (x + o, y, z - 0.145 / FT))

    def leg(self, name, x, y, length):
        """An upright truss that holds one up."""
        i = self.add('Truss', name, 'Rigging', Type='Vertical', Profile='Square', Length=length * FT,
                     Width=0.29, OriginX=x * FT, OriginY=y * FT, OriginZ=0.0, DirX=1.0, DirY=0.0)
        self.runs[name] = ('truss', i, lambda o: (x, y, o))

    def person(self, name, x, y, z=0.0):
        self._target(name, 'person', x, y, z, '#ffb400', PersonHeight='1.650')

    def mark(self, name, x, y, z=0.0):
        self._target(name, 'none', x, y, z, '#3cb4ff')

    def thing(self, name, kind, x, y, z=0.0):
        """A drum kit, a keyboard, a piano: what a person sits or stands at."""
        self._target(name, kind, x, y, z, '#ffb400')

    def line(self, name, x1, x2, y, z=0.0):
        e = self._target(name, 'line', (x1 + x2) / 2, y, z, '#3cb4ff')
        for dx in (-(x2 - x1) / 2, (x2 - x1) / 2):
            ET.SubElement(e, 'LinePoint', {'X': num(dx * FT), 'Y': '0.000', 'Z': '0.000'})

    def _target(self, name, kind, x, y, z, color, **more):
        i = self.add('StageTarget', name, 'Targets', X=x * FT, Y=y * FT, Z=z * FT, Color=color, Kind=kind, **more)
        self.targets[name] = i
        return self.mon['StageTarget'][i]

    # ---- the lights
    def light(self, name, kind, universe, on=None, at=None, aim=None, lens=None, facing=0.0, **rig):
        """on=(run, feet along it) hangs it; at=(x, y, z) stands it on the deck
        (or the platform named in deck=). aim=(x, y, z): where a light that
        doesn't move is focused."""
        man, model, mode, _ = KINDS[kind]
        channels, heads = mode_of(kind)
        if universe not in self.universes:
            self.universes.append(universe)
        address = self.next_address.get(universe, 0)
        assert address + channels <= 512, '%s: universe "%s" is full' % (self.name, universe)
        self.next_address[universe] = address + channels
        fid = len(self.lights)
        r = {'FID': str(fid), 'Truss': '4294967295', 'Offset': '0.000', 'Mounting': 'TopHung'}
        if on is not None:
            what, i, point = self.runs[on[0]]
            x, y, z = point(on[1])
            if what == 'truss':
                r.update({'Truss': str(i), 'Offset': num(on[1] * FT)})
            else:
                r.update({'Boom': str(i), 'BoomOfs': num(on[1] * FT), 'BoomAng': '0.0'})
        else:
            x, y, z = at
            r['Mounting'] = 'FloorMounted'
            if 'deck' in rig:
                r.update({'Deck': str(rig.pop('deck')), 'DeckH': '0.000'})
        r['PanZero'] = '%.1f' % facing
        if aim is not None:
            dx, dy, dz = aim[0] - x, aim[1] - y, aim[2] - z
            r['PanZero'] = '%.1f' % (math.degrees(math.atan2(-dx, dy)) % 360.0)
            r['AimDown'] = '%.1f' % math.degrees(math.atan2(-dz, math.hypot(dx, dy)))
        if lens is not None:
            r['Lens'] = '%.1f' % lens
        r.update({k: str(v) for k, v in rig.items()})
        self.lights.append(dict(name=name, kind=kind, man=man, model=model, mode=mode, channels=channels, heads=heads,
                                universe=self.universes.index(universe), address=address, pos=(x, y, z), rig=r))
        return name

    def group(self, name, folder, *rows):
        """rows: lists of light names, stage right to stage left, upstage row first."""
        self.groups.append((name, folder, rows))

    # ---- the file
    def xml(self):
        by = {l['name']: (i, l) for i, l in enumerate(self.lights)}
        assert len(by) == len(self.lights), 'two lights with one name in ' + self.name
        root = ET.Element('Workspace', {'xmlns': NS, 'CurrentWindow': 'ShowTreeView'})
        c = ET.SubElement(root, 'Creator')
        ET.SubElement(c, 'Name').text = 'qlcconsole'
        ET.SubElement(c, 'Version').text = '4.14.4+qlcconsole'
        ET.SubElement(c, 'Author').text = 'qlcconsole'
        eng = ET.SubElement(root, 'Engine')
        io = ET.SubElement(eng, 'InputOutputMap')
        ET.SubElement(io, 'BeatGenerator', {'BeatType': 'Disabled', 'BPM': '0'})
        for i, u in enumerate(self.universes):
            ET.SubElement(io, 'Universe', {'Name': u, 'ID': str(i)})
        for i, l in enumerate(self.lights):
            f = ET.SubElement(eng, 'Fixture')
            for tag, v in [('Manufacturer', l['man']), ('Model', l['model']), ('Mode', l['mode']), ('ID', i),
                           ('Name', l['name']), ('Universe', l['universe']), ('Address', l['address'])]:
                ET.SubElement(f, tag).text = str(v)
            if l['kind'] in LOOKS:
                ET.SubElement(f, 'StageLook').text = LOOKS[l['kind']]
            ET.SubElement(f, 'Channels').text = str(l['channels'])
        for i, (name, folder, rows) in enumerate(self.groups):
            g = ET.SubElement(eng, 'FixtureGroup', {'ID': str(i)})
            ET.SubElement(g, 'Name').text = name
            if folder:
                ET.SubElement(g, 'Path').text = folder
            cells = []
            for y, row in enumerate(rows):
                x = 0
                for n in row:
                    fid, l = by[n]
                    for h in range(l['heads']):
                        cells.append((x, y, fid, h))
                        x += 1
            ET.SubElement(g, 'Size', {'X': str(max(c[0] for c in cells) + 1), 'Y': str(len(rows))})
            for x, y, fid, h in cells:
                ET.SubElement(g, 'Head', {'X': str(x), 'Y': str(y), 'Fixture': str(fid)}).text = str(h)
        pal = 0

        def palette(**a):
            nonlocal pal
            ET.SubElement(eng, 'Palette', dict(ID=str(pal), **a))
            pal += 1
        for n, rgb in COLOURS:
            palette(Type='Color', Name=n, Value='#%s000000' % rgb)
        for n, v in LEVELS:
            palette(Type='Dimmer', Name=n, Value=str(v))
        # Shutters and aims are for moving lights: a stage with none has neither.
        if any(l['kind'] in MOVERS for l in self.lights):
            palette(Type='Shutter', Name='Open', Value='0')
            for n, i in self.targets.items():
                palette(Type='Aim', Name='Aim ' + n, StageTarget=str(i))
        w, d, h = self.size
        m = ET.SubElement(eng, 'Monitor', {'DisplayMode': '1', 'ShowLabels': '0', 'SnapDivisions': '1'})
        ET.SubElement(m, 'Grid', {'Width': str(w), 'Height': str(h), 'Depth': str(d), 'Units': '1'})
        for i, l in enumerate(self.lights):
            x, y, z = l['pos']
            ET.SubElement(m, 'FxItem', {'ID': str(i), 'XPos': num(x * FT * 1000), 'YPos': num(y * FT * 1000),
                                        'ZPos': num(z * FT), 'LayerId': self.layer('Lights')})
        for i, n in enumerate(LAYERS):
            ET.SubElement(m, 'MonitorLayer', {'ID': str(i), 'Name': n, 'Visible': '1', 'Labels': '0', 'Order': str(i)})
        ET.SubElement(m, 'ActiveLayer', {'ID': self.layer('Lights')})
        for tag in self.mon:
            for e in self.mon[tag]:
                m.append(e)
        for l in self.lights:
            ET.SubElement(m, 'FixtureRig', l['rig'])
        ET.indent(root, ' ')
        return ('<?xml version="1.0" encoding="UTF-8"?>\n<!DOCTYPE Workspace>\n'
                + ET.tostring(root, encoding='unicode') + '\n')


def spread(first, last, n):
    return [first + (last - first) * i / (n - 1) for i in range(n)]


def across(s, name, kind, universe, run, offsets, aim=None, **more):
    """A row of lights on a run, numbered from stage right. aim(x) gives where
    the one hung at x is focused."""
    out = []
    for i, o in enumerate(offsets):
        x = s.runs[run][2](o)[0]
        out.append(s.light('%s %d' % (name, i + 1), kind, universe, on=(run, o),
                           aim=aim(x) if aim else None, **more))
    return out


# ------------------------------------------------------------------ theatre --
def theatre():
    s = Stage('Theatre-Stage', 'Theatre stage', 56, 58, 24)
    mid = 28
    s.deck(0, 56, 36)
    s.house('House floor', 0, 36, 56, 22, -3.5)
    s.scenery('Cyc', CYC, mid, 2, 42, 18, '#e2e4ec')
    for n, y in enumerate([26, 19, 12]):
        for side, x in (('SR', 9), ('SL', 47)):
            s.scenery('Leg %d %s' % (n + 1, side), LEG, x, y, 6, 18, '#141418')
        s.scenery('Border %d' % (n + 1), BORDER, mid, y + 0.5, 44, 4, '#141418', Bottom=16)
    s.scenery('Main drape', DRAPE, mid, 29, 46, 18, '#761622', State='Open', OpeningWidth=40)
    s.scenery('Proscenium', PROSCENIUM, mid, 30, 56, 22, '#2e2c32', Thickness=1, OpeningWidth=40, OpeningHeight=17)
    s.pipe('FOH Pipe', 4, 52, 19, 48)
    for n, y in ((1, 27.5), (2, 20.5), (3, 13.5), (4, 7)):
        s.pipe('Electric %d' % n, 8, y, 19, 40)

    areas = {'SR': 16, 'C': 28, 'SL': 40}
    front = {}
    # Two lights an area, 45 degrees either side: the downstage areas from the
    # house, the upstage ones from the first electric.
    for row, run, y, lens in (('DS', 'FOH Pipe', 26, 30), ('US', 'Electric 1', 13, 45)):
        for where, x in areas.items():
            for side, off in (('SR', -8), ('SL', 8)):
                o = min(max(x + off - s.runs[run][2](0)[0], 1), (47 if row == 'DS' else 39))
                front[row, where, side] = s.light('Front %s%s from %s' % (row, where, side), 'profile', 'Front light',
                                                  on=(run, o), aim=(x, y, 5), lens=lens)
    tops = []
    for run, y, row in (('Electric 3', 11, 'US'), ('Electric 2', 19, 'DS')):
        tops.append(across(s, 'Top ' + row, 'par', 'Top light and cyc', run, spread(4, 36, 5),
                           aim=lambda x, y=y: (x, y, 0)))
    cyc = across(s, 'Cyc', 'cyc', 'Top light and cyc', 'Electric 4', spread(3, 37, 6), aim=lambda x: (x, 2, 8))
    movers = across(s, 'Special', 'spot', 'Moving lights', 'Electric 2', [8, 16, 24, 32])

    order = list(areas)
    rows = [[front[r, a, sd] for a in order for sd in ('SR', 'SL')] for r in ('US', 'DS')]
    s.group('Front Light', 'Front', *rows)
    s.group('Front US', 'Front', rows[0])
    s.group('Front DS', 'Front', rows[1])
    for sd in ('SR', 'SL'):
        s.group('Front from ' + sd, 'Front', *[[front[r, a, sd] for a in order] for r in ('US', 'DS')])
    for r in ('DS', 'US'):
        for a in order:
            s.group('Area ' + r + a, 'Areas', [front[r, a, 'SR'], front[r, a, 'SL']])
    s.group('Tops', 'Tops', *tops)
    s.group('Tops US', 'Tops', tops[0])
    s.group('Tops DS', 'Tops', tops[1])
    s.group('Cyc Lights', 'Cyc', cyc)
    s.group('Specials', 'Specials', movers)
    s.person('DS Center', mid, 27)
    s.person('Center', mid, 18)
    s.person('US Center', mid, 9)
    s.person('SR', 16, 20)
    s.person('SL', 40, 20)
    return s


# --------------------------------------------------------------------- rock --
def rock():
    s = Stage('Rock-Band-Stage', 'Rock band stage', 48, 48, 24)
    mid = 24
    s.deck(0, 48, 28)
    s.house('House floor', 0, 28, 48, 20, -4)
    s.scenery('Backdrop', BACKWALL, mid, 1.5, 40, 20, '#101014')
    riser = s.platform('Drum Riser', mid - 4, 6, 8, 8, 1.5)
    s.truss('Upstage Truss', 4, 4, 20, 40)
    s.truss('Mid Truss', 4, 15, 20, 40)
    s.truss('Front Truss', 4, 32, 20, 40)
    for n, y in (('Upstage', 4), ('Mid', 15), ('Front', 32)):
        s.leg('%s Tower SR' % n, 3, y, 20.5)
        s.leg('%s Tower SL' % n, 45, y, 20.5)

    front = across(s, 'Front Wash', 'par', 'Front truss', 'Front Truss', spread(4, 36, 8), aim=lambda x: (x, 21, 4))
    blind = across(s, 'Blinder', 'blinder', 'Front truss', 'Front Truss', [6.5, 15.5, 24.5, 33.5],
                   aim=lambda x: (x, 60, 0))
    # Hung facing the stage: a pan never has to swing round while it follows the band.
    keys = across(s, 'Key Spot', 'spot', 'Front truss', 'Front Truss', [2, 20, 38], facing=180.0)
    wash = across(s, 'Mid Wash', 'wash', 'Mid truss', 'Mid Truss', spread(3, 37, 6))
    spots = across(s, 'Mid Spot', 'spot', 'Mid truss', 'Mid Truss', [6.4, 16, 24, 33.6])
    back = across(s, 'Back Par', 'par', 'Upstage truss and floor', 'Upstage Truss', spread(4, 36, 6),
                  aim=lambda x: (x, 14, 0))
    beams = across(s, 'Truss Beam', 'beam', 'Upstage truss and floor', 'Upstage Truss', spread(1.5, 38.5, 6))
    strobes = across(s, 'Strobe', 'strobe', 'Upstage truss and floor', 'Upstage Truss', [13, 27],
                     aim=lambda x: (x, 40, 0))
    floor = [s.light('Floor Beam %d' % (i + 1), 'beam', 'Upstage truss and floor', at=(x, 4, 0))
             for i, x in enumerate([7, 13, 35, 41])]

    s.group('Front Wash', 'Front', front)
    s.group('Front Wash SR', 'Front', front[:4])
    s.group('Front Wash SL', 'Front', front[4:])
    s.group('Key Spots', 'Front', keys)
    s.group('Blinders', 'Hits', blind)
    s.group('Strobes', 'Hits', strobes)
    s.group('Mid Washes', 'Movers', wash)
    s.group('Mid Spots', 'Movers', spots)
    s.group('Truss Beams', 'Movers', beams)
    s.group('Floor Beams', 'Movers', floor)
    s.group('All Beams', 'Movers', beams, floor)
    s.group('Back Pars', 'Back', back)
    s.group('Back Pars Odd', 'Back', back[0::2])
    s.group('Back Pars Even', 'Back', back[1::2])
    s.person('Vocal', mid, 24)
    s.person('Guitar', 13, 20)
    s.person('Bass', 35, 20)
    s.thing('Keys', 'keyboard', 38, 12)
    s.thing('Drums', 'drumkit', mid, 10, 1.5)
    s.line('Band Line', 10, 38, 22)
    # Over the crowd's heads: beams swept here stay out of their eyes.
    s.mark('Over the Crowd', mid, 48, 12)
    return s


# ----------------------------------------------------------------------- dj --
def dj():
    s = Stage('DJ-Stage', 'DJ stage', 36, 40, 18)
    mid = 18
    s.deck(0, 36, 16)
    s.house('Dance floor', 0, 16, 36, 24, -2)
    s.scenery('Backdrop', BACKWALL, mid, 1, 28, 13, '#101014')
    booth = s.platform('DJ Booth', mid - 4, 9, 8, 2.5, 3.5, color='#1c1c20', Prop='Box')
    s.truss('Truss', 4, 4, 14, 28)
    s.leg('Truss Tower SR', 3.5, 4, 14.5)
    s.leg('Truss Tower SL', 32.5, 4, 14.5)
    s.leg('Totem SR', 5, 13.5, 9)
    s.leg('Totem SL', 31, 13.5, 9)

    spots = across(s, 'Truss Spot', 'club spot', 'Moving lights', 'Truss', [4, 10.5, 17.5, 24])
    wash = across(s, 'Truss Wash', 'club wash', 'Moving lights', 'Truss', [1.5, 7.3, 20.7, 26.5])
    totem = [s.light('Totem Spot %s' % sd, 'club spot', 'Moving lights', on=('Totem ' + sd, 9),
                     Mounting='FloorMounted') for sd in ('SR', 'SL')]
    strobes = across(s, 'Strobe', 'strobe', 'Pars, bars and strobes', 'Truss', [12.8, 15.2], aim=lambda x: (x, 30, 0))
    pars = across(s, 'Dance Floor Par', 'par', 'Pars, bars and strobes', 'Truss', [2.8, 5.7, 9, 19, 22.3, 25.2],
                  aim=lambda x: (mid + (x - mid) * 1.1, 22, -2))
    face = [s.light('DJ Face %s' % sd, 'par', 'Pars, bars and strobes', on=('Totem ' + sd, 8),
                    aim=(mid, 7.5, 5)) for sd in ('SR', 'SL')]
    # The bars up the backdrop stand on end; the booth's two lie across its front.
    bars = [s.light('Upright Bar %d' % (i + 1), 'pixel bar', 'Pixel bars', at=(x, 2.5, 3), SM=1, SA='90.0')
            for i, x in enumerate([7, 10, 13, 23, 26, 29])]
    front = [s.light('Booth Bar %s' % sd, 'pixel bar', 'Pixel bars', at=(x, 11.5, 1.75), Riser=booth, RiserFace=0,
                     RiserU=num(u * FT), RiserV=num(1.75 * FT), SM=1)
             for sd, x, u in (('SR', mid - 2, 2), ('SL', mid + 2, 6))]

    s.group('Truss Spots', 'Movers', spots)
    s.group('Truss Washes', 'Movers', wash)
    s.group('Totem Spots', 'Movers', totem)
    s.group('All Spots', 'Movers', spots, totem)
    s.group('Dance Floor Pars', 'Dance floor', pars)
    s.group('Dance Floor Odd', 'Dance floor', pars[0::2])
    s.group('Dance Floor Even', 'Dance floor', pars[1::2])
    s.group('Upright Bars', 'Bars', bars)
    s.group('Booth Front', 'Bars', front)
    s.group('DJ Face Light', 'DJ', face)
    s.group('Strobes', 'Hits', strobes)
    s.person('DJ', mid, 7.5)
    s.mark('Dance Floor', mid, 26, -2)
    s.line('Dance Floor Line', 8, 28, 24, -2)
    s.mark('Over the Crowd', mid, 40, 9)
    return s


# -------------------------------------------------------------------- dance --
def dance():
    s = Stage('Dance-Stage', 'Dance stage', 60, 56, 24)
    mid = 30
    s.deck(0, 60, 36)
    s.house('House floor', 0, 36, 60, 20, -3.5)
    s.scenery('Cyc', CYC, mid, 2, 44, 18, '#e2e4ec')
    for n, y in enumerate([28, 20, 12]):
        for side, x in (('SR', 8), ('SL', 52)):
            s.scenery('Leg %d %s' % (n + 1, side), LEG, x, y + 2.5, 6, 18, '#141418')
        s.scenery('Border %d' % (n + 1), BORDER, mid, y + 2, 48, 4, '#141418', Bottom=16)
    s.pipe('FOH Pipe', 6, 50, 19, 48)
    for n, y in ((1, 27), (2, 19), (3, 11), (4, 7)):
        s.pipe('Electric %d' % n, 10, y, 19, 40)

    sides = {}
    # Side light is what shapes a dancer: a boom in each wing, a light at the
    # shin, the waist and the head.
    for wing, y in ((1, 28), (2, 20), (3, 12)):
        for sd, x, far in (('SR', 8, 1), ('SL', 52, -1)):
            run = 'Boom %d %s' % (wing, sd)
            s.boom(run, x, y, 10)
            for part, h, z in (('Shin', 1.5, 2), ('Mid', 5, 3.5), ('Head', 8.5, 4)):
                sides[wing, sd, part] = s.light('%s %d %s' % (part, wing, sd), 'profile jr', 'Side light',
                                                on=(run, h), aim=(x + far * 24, y, z), lens=36)
    front = across(s, 'Front', 'profile', 'Front, tops and cyc', 'FOH Pipe', spread(8, 40, 6),
                   aim=lambda x: (x, 24, 4), lens=36)
    tops = []
    for run, y, row in (('Electric 3', 10, 'US'), ('Electric 2', 18, 'CS'), ('Electric 1', 26, 'DS')):
        tops.append(across(s, 'Top ' + row, 'par', 'Front, tops and cyc', run, spread(4, 36, 5),
                           aim=lambda x, y=y: (x, y, 0)))
    cyc = across(s, 'Cyc', 'cyc', 'Front, tops and cyc', 'Electric 4', spread(3, 37, 6), aim=lambda x: (x, 2, 8))
    movers = across(s, 'Mover', 'spot', 'Moving lights', 'Electric 2', [8, 16, 24, 32])

    wings = (3, 2, 1)       # upstage first
    parts = ('Head', 'Mid', 'Shin')
    s.group('Side Light', 'Sides', *[[sides[w, sd, p] for sd in ('SR', 'SL')] for w in wings for p in parts])
    for sd in ('SR', 'SL'):
        s.group('Sides ' + sd, 'Sides', *[[sides[w, sd, p] for w in wings] for p in parts])
    for p, n in (('Shin', 'Shins'), ('Mid', 'Mids'), ('Head', 'Heads')):
        s.group(n, 'Sides', *[[sides[w, sd, p] for sd in ('SR', 'SL')] for w in wings])
    for w in (1, 2, 3):
        s.group('Wing %d' % w, 'Sides', *[[sides[w, sd, p] for sd in ('SR', 'SL')] for p in parts])
    s.group('Front Light', 'Front', front)
    s.group('Tops', 'Tops', *tops)
    for row, t in zip(('US', 'CS', 'DS'), tops):
        s.group('Tops ' + row, 'Tops', t)
    s.group('Cyc Lights', 'Cyc', cyc)
    s.group('Movers', 'Movers', movers)
    s.person('Center', mid, 20)
    s.person('DS Center', mid, 29)
    s.person('US Center', mid, 10)
    s.person('DSR', 18, 28)
    s.person('DSL', 42, 28)
    s.line('Center Line', 16, 44, 20)
    return s


# ------------------------------------------------------------------ concert --
def concert():
    s = Stage('Band-and-Choir-Concert', 'Band and choir concert', 56, 52, 24)
    mid = 28
    s.deck(0, 56, 36)
    s.house('House floor', 0, 36, 56, 16, -3.5)
    s.scenery('Back wall', BACKWALL, mid, 1, 50, 18, '#8c7a62')
    for row, y, h in ((3, 4, 2), (2, 7, 1.33), (1, 10, 0.67)):
        for unit in range(4):
            s.platform('Choir Riser %d-%d' % (row, unit + 1), mid - 16 + unit * 8, y, 8, 3, h)
    podium = s.platform('Podium', mid - 1.5, 30, 3, 3, 0.67)
    s.pipe('FOH Pipe', 4, 50, 19, 48)
    for n, y in ((1, 26), (2, 14)):
        s.pipe('Electric %d' % n, 6, y, 19, 44)

    choir = across(s, 'Choir Front', 'fresnel', 'White light', 'Electric 1', spread(4, 40, 6),
                   aim=lambda x: (mid + (x - mid) * 0.85, 8, 5), lens=30)
    band = across(s, 'Band Front', 'fresnel', 'White light', 'FOH Pipe', spread(3, 45, 8),
                  aim=lambda x: (mid + (x - mid) * 0.9, 24, 4), lens=30)
    tops = [across(s, 'Top US', 'par', 'Colour', 'Electric 2', spread(3, 41, 6), aim=lambda x: (x, 11, 0)),
            across(s, 'Top DS', 'par', 'Colour', 'Electric 1', spread(6, 38, 6), aim=lambda x: (x, 23, 0))]
    wall = [s.light('Wall Uplight %d' % (i + 1), 'par', 'Colour', at=(x, 2.6, 0), aim=(x, 1, 10))
            for i, x in enumerate(spread(7, 49, 8))]
    solo = across(s, 'Solo Spot', 'spot', 'Moving lights', 'Electric 1', [14, 30])

    s.group('White Wash', 'White', choir, band)
    s.group('Choir Front', 'White', choir)
    s.group('Band Front', 'White', band)
    s.group('Tops', 'Colour', *tops)
    s.group('Tops US', 'Colour', tops[0])
    s.group('Tops DS', 'Colour', tops[1])
    s.group('Back Wall', 'Colour', wall)
    s.group('Solo Spots', 'Solo', solo)
    s.person('Conductor', mid, 31.5, 0.67)
    s.person('Soloist', mid - 7, 31)
    s.person('Announcer', 46, 32)
    s.thing('Piano', 'grandpiano', 10, 24)
    s.line('Choir Line', 13, 43, 8.5, 1.33)
    return s


# ----------------------------------------------------------------- assembly --
def assembly():
    s = Stage('Assembly-Stage', 'Assembly or talk', 44, 44, 18)
    mid = 22
    s.deck(0, 44, 24)
    s.house('House floor', 0, 24, 44, 20, -3)
    s.scenery('Curtain', DRAPE, mid, 4, 36, 14, '#1f3a68')
    lectern = s.platform('Lectern', 9, 17, 2, 1.5, 3.75, color='#5a3d26', Prop='Box')
    s.platform('Panel Table', mid + 3, 11, 10, 2.5, 2.5, color='#26262b', Prop='Box')
    s.pipe('FOH Pipe', 4, 38, 14, 36)
    s.pipe('Electric 1', 4, 18, 14, 36)

    lect = [s.light('Lectern from %s' % sd, 'profile jr', 'All lights', on=('FOH Pipe', o), aim=(10, 15.5, 5), lens=25)
            for sd, o in (('SR', 2), ('SL', 12))]
    front = across(s, 'Front', 'profile jr', 'All lights', 'FOH Pipe', [5, 15, 21, 31],
                   aim=lambda x: (mid + (x - mid) * 0.9, 16, 4), lens=50)
    panel = across(s, 'Panel', 'profile jr', 'All lights', 'Electric 1', [20, 28], aim=lambda x: (x + 2, 9.5, 4), lens=50)
    tops = across(s, 'Top', 'par', 'All lights', 'Electric 1', spread(5, 31, 4), aim=lambda x: (x, 13, 0))
    ups = [s.light('Curtain Uplight %d' % (i + 1), 'par', 'All lights', at=(x, 6, 0), aim=(x, 4, 8))
           for i, x in enumerate(spread(7, 37, 8))]

    s.group('Front Wash', 'White', front)
    s.group('Lectern', 'White', lect)
    s.group('Panel Table', 'White', panel)
    s.group('Tops', 'Colour', tops)
    s.group('Curtain', 'Colour', ups)
    s.person('Speaker', 10, 15.5)
    s.person('Center', mid, 18)
    s.line('Panel', mid + 5, mid + 11, 9.5)
    return s


STAGES = [theatre, rock, dj, dance, concert, assembly]


def main(args):
    check = '--check' in args
    names = [a for a in args if not a.startswith('--')]
    bad = 0
    for make in STAGES:
        if names and make.__name__ not in names:
            continue
        s = make()
        path = os.path.join(OUT, s.name + '.qlcc')
        xml = s.xml()
        if check:
            with open(path, encoding='utf-8') as f:
                if f.read() != xml:
                    print('%s is not what tools/make-show-templates.py writes' % path)
                    bad = 1
            continue
        with open(path, 'w', encoding='utf-8') as f:
            f.write(xml)
        print('%-24s %2d lights, %2d groups, %d targets, %d universes, %d KB' % (
            s.name, len(s.lights), len(s.groups), len(s.targets), len(s.universes), len(xml) // 1024))
    return bad


if __name__ == '__main__':
    sys.exit(main(sys.argv[1:]))
