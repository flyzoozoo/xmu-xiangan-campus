"""Compile the project-owned version of the campus data for the packaged player.

Only used at build time. The packaged game has no Python dependency. Rebuilding
uses the local inputs exclusively, including the original lower/upper masks.
"""
from pathlib import Path
from struct import pack, unpack_from
import hashlib
import json
import zlib


HERE = Path(__file__).resolve().parents[1]
DATA = HERE / 'Data'
WALK = HERE / 'XiangAn/Content/Walk'


def json_file(path):
    return json.loads(path.read_text(encoding='utf-8-sig'))


def raw(name):
    return zlib.decompress((DATA / (name + '.z')).read_bytes())


def store(filename, value):
    path = WALK / filename
    tmp = path.with_suffix('.tmp')
    tmp.write_bytes(value)
    tmp.replace(path)
    print(filename, len(value), hashlib.sha256(value).hexdigest())


def compile_ground():
    m = json_file(DATA / 'nav.json')
    lib = json_file(WALK / 'walk.json')
    width, height = m['size']
    x0, y0, cell, cols, rows = m['grade']
    b = bytearray(b'XAWK0001')
    b += pack('<2d4I3d2I', *m['pts'], width, height, m['scale'], m['stride'],
              x0, y0, cell, cols, rows)
    b += pack('<8d', *lib['bounds'], lib['radius'], lib['eye'], lib['speed'], lib['fov'])
    for name in ('boxes', 'lower', 'front', 'posts', 'upper', 'south', 'north'):
        b += pack('<I', len(lib[name]))
        for row in lib[name]:
            n = 4 if name in ('boxes','lower','front') else 3 if name in ('posts','upper') else 2
            b += pack('<%dd' % n, *row)
    b += pack('<I', len(m['planes']))
    for *plane, ring in m['planes']:
        b += pack('<7dI', *plane, len(ring))
        for pt in ring:
            b += pack('<2d', *pt)
    for name, count in (('topography', cols*rows*2), ('access', m['stride']*height*m['scale']),
                        ('sky', width*height), ('surface', width*height*4)):
        v = raw(name)
        if len(v) != count:
            raise ValueError('incompatible ' + name)
        b += v
    v = raw('headroom')
    if len(v) % 5:
        raise ValueError('truncated headroom')
    b += pack('<I', len(v)//5) + v
    store('Ground.bin', b)


def compile_portals():
    net = raw('interchange')
    data = (WALK / 'walkways.z').read_bytes()
    m, w, h, shift, t, p, n, k = unpack_from('<8I', net)
    pos = unpack_from('<%dI' % t, net, 32)
    offsets = unpack_from('<%dI' % t, net, 32 + 4*t)
    if not (pos[-1] == len(data) and t == (w//m)*(h//m)+1 and w % m == h % m == 0):
        raise ValueError('incompatible road cache')
    for i in range(t-1):
        a,b = pos[i:i+2]
        if a != b and len(zlib.decompress(data[a:b])) != (1+offsets[i+1]-offsets[i])*m*m:
            raise ValueError('tile policy mismatch at ' + str(i))
    store('Network.bin', net)


if __name__ == '__main__':
    compile_ground()
    compile_portals()
