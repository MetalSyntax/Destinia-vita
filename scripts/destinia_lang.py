#!/usr/bin/env python3
"""Extra-language text patches for DESTINIA (assets/<lang>/*).

  python3 scripts/destinia_lang.py export es   # write/refresh translation templates
  python3 scripts/destinia_lang.py build  es   # pack them into ux0_data/destinia/assets/<dir>/
  python3 scripts/destinia_lang.py test        # self-check: identity repack == original
  python3 scripts/destinia_lang.py zip         # build/destinia_vita_traduccion_ES_PT.zip

Sources are ALWAYS the untouched English files in destinia_extract/assets/
(*_en.*, what the engine opens with isKorean = 0). Templates live in
destinia_translation/<lang>/<file>.json as a list of {"en", "tr", "max"?}
(unique English strings; empty "tr" = keep English).

Formats (verified against the loaders in libdestinia_jni.so, all little endian,
plain files - IO_loadRes only inflates when the data starts with "ZCP"):
  .tdt  u16 n, n x (u16 len, bytes)         GameUI_loadTDT / loadGameTxt / copyTDT
        gametxt: copied into MMain+0xa24, 12000 bytes incl. NULs (MMain._14596_ follows)
        nick: copied into 40-byte slots; help_touch: titles into 16-byte slots
  .gdt  fixed records with NUL-padded text columns (COLS)
        item 0xa6 (name 32 @0xe, desc 120 @0x2e)   loadItemInfo
        quest/quest_hard 0xac (32 @0x14, 84 @0x34, 36 @0x88)   loadQuestData
        mon_data 0x20 (name 20 @0xc)   loadMonInfoData
  .ddt  u16 n, n x (u32 off, u16 size); block = u16 lines, lines x (u16 text_off,
        u16 npc, u16 side), text blob of NUL-terminated lines   loadDialogData
  .sdt  u8 n, n x (u16 off, u16 size); bytecode, op 0x0d = u16 len + text + 1 byte,
        text copied into Game+0x140c (80 bytes incl. NUL)   loadScriptData/procScript
Literal "\\n" (backslash, n) is the engine's line break. The font is ASCII +
EUC-KR (any byte >= 0x80 starts a Korean glyph). Accented letters are drawn with
extra glyphs written into a copy of the game font (assets/<dir>/dotum08.fnt, see
FONT_*): the most frequent ones replace ASCII glyphs no displayed text uses
(6 px, same cell as the letters), the rest replace the last Hangul syllables
(2 bytes, 10 px cell). Anything else is folded to plain ASCII.
"""
import json, os, re, struct, sys, unicodedata, zipfile, hashlib, zlib

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, 'destinia_extract/assets')
TPL = os.path.join(ROOT, 'destinia_translation')
OUT = os.path.join(ROOT, 'ux0_data/destinia/assets')
LANG_DIR = {'es': 'es', 'pt': 'pt'}  # must match langs[] in source/options.c
SO = os.path.join(ROOT, 'destinia_extract/lib/armeabi/libdestinia_jni.so')
LIB = '_libdestinia'  # template for UI strings hardcoded in the .so

TDT = ['gametxt_en.tdt', 'help_touch_en.tdt', 'char_name_en.tdt', 'nick_en.tdt',
       'equip_name_en.tdt', 'equip_head_en.tdt', 'qitem_name_en.tdt', 'pet_skill_en.tdt',
       'mapname0_en.tdt', 'mapname1_en.tdt', 'mapname2_en.tdt',
       'skill0_desc_en.tdt', 'skill1_desc_en.tdt', 'skill2_desc_en.tdt',
       'attr0_desc_en.tdt', 'attr1_desc_en.tdt', 'attr2_desc_en.tdt']
GDT = {'item_en.gdt': (0xa6, [(0xe, 32), (0x2e, 120)]),
       'quest_en.gdt': (0xac, [(0x14, 32), (0x34, 84), (0x88, 36)]),
       'quest_hard_en.gdt': (0xac, [(0x14, 32), (0x34, 84), (0x88, 36)]),
       'mon_data_en.gdt': (0x20, [(0xc, 20)])}
DDT = ['0_en.ddt', '1_en.ddt']
SDT = ['script_en.sdt']
GAMETXT_MAX = 12000
# .so .rodata strings: vaddr (== file offset, first PT_LOAD), slot = bytes up to next string - 1
SO_STRINGS = [0x4011c, 0x40140, 0x408a0, 0x408b4, 0x40bf4, 0x40fa4, 0x413d4, 0x413d8]
TOKEN = re.compile(r'\\n|\n|%[0-9.]*[a-z]|<C[0-9]*>')


def rd(name):
    return open(os.path.join(SRC, name), 'rb').read()


# ---------------------------------------------------------------- containers
def tdt_read(d):
    n, = struct.unpack_from('<H', d)
    p, out = 2, []
    for _ in range(n):
        l, = struct.unpack_from('<H', d, p)
        out.append(d[p + 2:p + 2 + l])
        p += 2 + l
    assert p == len(d)
    return out


def tdt_pack(strs):
    return struct.pack('<H', len(strs)) + b''.join(struct.pack('<H', len(s)) + s for s in strs)


def gdt_read(name, d):
    rec, cols = GDT[name]
    assert len(d) % rec == 0
    return [d[r + o:r + o + w].split(b'\0')[0] for r in range(0, len(d), rec) for o, w in cols]


def gdt_pack(name, d, strs):
    rec, cols = GDT[name]
    b, it = bytearray(d), iter(strs)
    for r in range(0, len(d), rec):
        for o, w in cols:
            s = next(it)
            old = d[r + o:r + o + w]
            if s == old.split(b'\0')[0]:
                continue  # keep the original bytes (incl. any garbage after the NUL)
            assert len(s) < w, (name, s)
            b[r + o:r + o + w] = s.ljust(w, b'\0')
    return bytes(b)


def ddt_blocks(d):
    n, = struct.unpack_from('<H', d)
    return [struct.unpack_from('<IH', d, 2 + 6 * i) for i in range(n)]


def ddt_read(d):
    out = []
    for off, sz in ddt_blocks(d):
        if not sz:
            continue
        nl, = struct.unpack_from('<H', d, off)
        meta = [struct.unpack_from('<3H', d, off + 2 + 6 * i) for i in range(nl)]
        blob = d[off + 2 + 6 * nl:off + sz]
        for t, _, _ in meta:
            out.append(blob[t:blob.index(b'\0', t)])
    return out


def ddt_pack(d, strs):
    it, idx, body = iter(strs), [], b''
    blocks = ddt_blocks(d)
    base = 2 + 6 * len(blocks)
    for off, sz in blocks:
        if not sz:
            idx.append((0, 0)) if off == 0 else idx.append((base + len(body), 0))
            continue
        nl, = struct.unpack_from('<H', d, off)
        meta = [struct.unpack_from('<3H', d, off + 2 + 6 * i) for i in range(nl)]
        blob_len = sz - 2 - 6 * nl
        blob, newmeta = b'', []
        for t, a, b in meta:
            newmeta.append((len(blob), a, b))
            blob += next(it) + b'\0'
        # original blob = exactly the lines in order (checked by `test`)
        assert blob_len >= 0
        blk = struct.pack('<H', nl) + b''.join(struct.pack('<3H', *m) for m in newmeta) + blob
        assert len(blk) <= 0xFFFF and len(blob) <= 0xFFFF
        idx.append((base + len(body), len(blk)))
        body += blk
    return struct.pack('<H', len(blocks)) + b''.join(struct.pack('<IH', *i) for i in idx) + body


SDT_OP = re.compile(rb'\x0d(..)', re.S)


def sdt_scan(blk):
    """Text ops in a script block: (start, end) of the u16 len + text."""
    hits, p = [], 0
    while True:
        m = SDT_OP.search(blk, p)
        if not m:
            return hits
        l, = struct.unpack('<H', m.group(1))
        t = blk[m.end():m.end() + l]
        if 0 < l < 80 and len(t) == l and all(0x20 <= c < 0x7f for c in t) and m.end() + l < len(blk):
            hits.append((m.start() + 1, m.end() + l))
            p = m.end() + l
        else:
            p = m.start() + 1


def sdt_blocks(d):
    return [struct.unpack_from('<HH', d, 1 + 4 * i) for i in range(d[0])]


def sdt_read(d):
    out = []
    for off, sz in sdt_blocks(d):
        blk = d[off:off + sz]
        out += [blk[a + 2:b] for a, b in sdt_scan(blk)]
    return out


def sdt_pack(d, strs):
    it, blocks = iter(strs), sdt_blocks(d)
    base = 1 + 4 * len(blocks)
    idx, body, seen = [], b'', {}
    for off, sz in blocks:
        if (off, sz) in seen:  # shared/empty entries keep pointing at the same block
            idx.append(seen[(off, sz)])
            continue
        blk = d[off:off + sz]
        nb, p = b'', 0
        for a, b in sdt_scan(blk):
            s = next(it)
            assert len(s) < 80, s
            nb += blk[p:a] + struct.pack('<H', len(s)) + s
            p = b
        nb += blk[p:]
        seen[(off, sz)] = (base + len(body), len(nb))
        idx.append(seen[(off, sz)])
        body += nb
    out = bytes([len(blocks)]) + b''.join(struct.pack('<HH', *i) for i in idx) + body
    assert len(out) <= 0xFFFF
    return out


# ------------------------------------------------------------------ registry
def strings(name):
    d = rd(name)
    if name in TDT: return tdt_read(d)
    if name in GDT: return gdt_read(name, d)
    if name in DDT: return ddt_read(d)
    return sdt_read(d)


def pack(name, strs):
    d = rd(name)
    if name in TDT: return tdt_pack(strs)
    if name in GDT: return gdt_pack(name, d, strs)
    if name in DDT: return ddt_pack(d, strs)
    return sdt_pack(d, strs)


def limits(name):
    """Hard byte limit per string index (None = dynamic)."""
    ss = strings(name)
    if name in GDT:
        _, cols = GDT[name]
        return [cols[i % len(cols)][1] - 1 for i in range(len(ss))]
    if name == 'nick_en.tdt': return [39] * len(ss)
    if name == 'help_touch_en.tdt': return [15 if len(s) <= 15 else None for s in ss]
    if name in SDT: return [79] * len(ss)
    return [None] * len(ss)


ALL = TDT + list(GDT) + DDT + SDT


def so_strings():
    d = open(SO, 'rb').read()
    out = []
    for a in SO_STRINGS:
        e = d.index(b'\0', a)
        n = e
        while d[n] == 0: n += 1
        out.append((a, n - a - 1, d[a:e]))
    return out


# ------------------------------------------------------------------- folding
FOLD = {'ñ': 'n', 'Ñ': 'N', '¿': '', '¡': '', '“': '"', '”': '"', '‘': "'", '’': "'",
        '–': '-', '—': '-', '…': '...', '«': '"', '»': '"', 'º': 'o', 'ª': 'a'}


# dotum08.fnt (ZCP: "ZCP\0", u32 zsize, u32 size, zlib) = 95 ASCII glyphs (33..127,
# 9 bytes, 6x11) + 2350 KS X 1001 Hangul (13 bytes, 10x10), LSB-first bit stream,
# pixel i at (i % w, i / w)  (Font_drawString / _setFontBuf). English never shows
# Hangul (isKorean = 0) nor the ASCII codes below (checked by `test`).
FONT = 'dotum08.fnt'
FONT_ASCII = dict(zip('áíãéóêçúñ', '^`{|}@_;\x7f'))
FONT_WIDE = '¡¿ÉÁÍÓÚÑÜÇÃÕÂÊÔÀôàõâüèìòù'  # -> 0xC8, 0xFE - i (last Hangul row)
ACC = {'´': ['....#.', '...#..'], '`': ['..#...', '...#..'], '^': ['...#..', '..#.#.'],
       '~': ['..##.#', '.#..#.'], '¨': ['......', '..#.#.']}
BASE = {'á': 'a´', 'é': 'e´', 'í': 'i´', 'ó': 'o´', 'ú': 'u´', 'à': 'a`', 'è': 'e`', 'ì': 'i`',
        'ò': 'o`', 'ù': 'u`', 'â': 'a^', 'ê': 'e^', 'ô': 'o^', 'ã': 'a~', 'õ': 'o~', 'ñ': 'n~',
        'ü': 'u¨', 'ç': 'c,'}
BASE.update({c.upper(): b.upper()[0] + b[1] for c, b in BASE.items()})


def wide_code(i):
    return bytes([0xC8, 0xFE - i])


def encode(s):
    out = b''
    for c in s:
        if c in FONT_ASCII: out += FONT_ASCII[c].encode()
        elif c in FONT_WIDE: out += wide_code(FONT_WIDE.index(c))
        else: out += fold(c)
    return out


def font_glyph(u, c):
    """6x11 rows of a new glyph built from the game's own letters + accent."""
    def asc(ch):
        o = (ord(ch) - 33) * 9
        b = [(u[o + (i >> 3)] >> (i & 7)) & 1 for i in range(66)]
        return [''.join('#' if b[y * 6 + x] else '.' for x in range(6)) for y in range(11)]
    if c in '¡¿':
        g = asc('!' if c == '¡' else '?')[1:9][::-1]  # upside down, one row lower
        return ['......'] * 2 + ([r[::-1] for r in g] if c == '¿' else g) + ['......']
    base, acc = BASE[c][0], BASE[c][1]
    g = asc(base)
    if acc == ',':  # cedilla under the descender line
        g[9], g[10] = '...#..', '..#...'
        return g
    if base.islower():
        g[1], g[2] = ACC[acc]
        if base == 'i': g[2] = '......'  # accent replaces the dot, kept off the stem
        return g
    # capital: squeeze rows 1-8 into 2-8 (drop a repeated row) and put the accent on 0-1
    body = g[1:9]
    k = next((r for r in range(1, 7) if body[r] == body[r + 1]), 1)
    body = body[:k] + body[k + 1:]
    return [ACC[acc][0], ACC[acc][1]] + body + g[9:]


def make_font():
    d = rd(FONT)
    assert d[:4] == b'ZCP\0'
    u = bytearray(zlib.decompress(d[12:]))
    assert len(u) == struct.unpack_from('<I', d, 8)[0] == 95 * 9 + 2350 * 13
    def put(off, w, h, rows):
        bits = bytearray((len(u[off:off + (w * h + 7) // 8])))
        for y in range(h):
            for x in range(w):
                if rows[y][x] == '#': bits[(y * w + x) >> 3] |= 1 << ((y * w + x) & 7)
        u[off:off + len(bits)] = bits
    for c, a in FONT_ASCII.items():
        put((ord(a) - 33) * 9, 6, 11, font_glyph(u, c))
    for i, c in enumerate(FONT_WIDE):
        g = font_glyph(u, c)
        pad = 4 if c in '¡¿' else 2  # inverted marks hug the following word
        rows = ['.' * pad + r + '.' * (4 - pad) for r in g[:10]]
        b1, b2 = wide_code(i)
        put(855 + ((b1 - 0xB0) * 94 + b2 - 0xA1) * 13, 10, 10, rows)
    return bytes(u)  # stored raw: IO_loadRes only inflates "ZCP" data


def fold(s):
    s = ''.join(FOLD.get(c, c) for c in s)
    s = unicodedata.normalize('NFKD', s)
    s = ''.join(c for c in s if not unicodedata.combining(c))
    b = s.encode('ascii', 'strict')
    return b


# ------------------------------------------------------------------- commands
def tpl_path(lang, name):
    return os.path.join(TPL, lang, name + '.json')


def export(lang):
    os.makedirs(os.path.join(TPL, lang), exist_ok=True)
    for name in ALL + [LIB]:
        if name == LIB:
            ents = [(s.decode(), cap) for _, cap, s in so_strings()]
        else:
            ents = list(zip([s.decode('latin-1') for s in strings(name)], limits(name)))
        old = {}
        if os.path.exists(tpl_path(lang, name)):
            old = {e['en']: e.get('tr', '') for e in json.load(open(tpl_path(lang, name)))}
        rows, seen = [], {}
        for en, mx in ents:
            if not en.strip() or en == '.' or en.startswith('<---') or any(ord(c) > 0x7e for c in en):
                continue  # empty / section markers / Korean-only (never shown with isKorean = 0)
            if en in seen:
                r = seen[en]
                if mx is not None: r['max'] = min(r.get('max', mx), mx)
                continue
            r = {'en': en, 'tr': old.get(en, '')}
            if mx is not None: r['max'] = mx
            seen[en] = r
            rows.append(r)
        json.dump(rows, open(tpl_path(lang, name), 'w'), ensure_ascii=False, indent=1)
    print('templates in', os.path.join(TPL, lang))


def table(lang, name):
    p = tpl_path(lang, name)
    if not os.path.exists(p): return {}
    t, bad = {}, 0
    for e in json.load(open(p)):
        tr = e.get('tr', '')
        if not tr: continue
        b = encode(tr.replace(';', ','))  # ';' is a font slot
        if sorted(TOKEN.findall(e['en'])) != sorted(TOKEN.findall(b.decode('latin-1'))):
            print('  token mismatch %s: %r -> %r' % (name, e['en'], tr)); bad += 1; continue
        if 'max' in e and len(b) > e['max']:
            print('  too long (%d>%d) %s: %r' % (len(b), e['max'], name, tr)); bad += 1; continue
        t[e['en'].encode('latin-1')] = b
    if bad: sys.exit('fix the entries above')
    return t


def build(lang):
    out = os.path.join(OUT, LANG_DIR[lang])
    os.makedirs(out, exist_ok=True)
    n_tr = n_all = 0
    for name in ALL:
        t = table(lang, name)
        if not t: continue
        src = strings(name)
        new = [t.get(s, s) for s in src]
        n_tr += sum(1 for s in src if s in t); n_all += len(src)
        if name == 'gametxt_en.tdt':
            used = sum(len(s) + 1 for s in new)
            assert used <= GAMETXT_MAX, 'gametxt %d > %d bytes' % (used, GAMETXT_MAX)
        data = pack(name, new)
        assert strings_of(name, data) == new, name
        open(os.path.join(out, name), 'wb').write(data)
    t = table(lang, LIB)
    with open(os.path.join(out, 'libstrings.txt'), 'wb') as f:
        f.write(b'# sha1 %s\n' % so_sha1().encode())
        for a, cap, s in so_strings():
            if s in t: f.write(b'%x\t%d\t%s\t%s\n' % (a, cap, s, t[s]))
    open(os.path.join(out, FONT), 'wb').write(make_font())
    print('%s: %d/%d strings translated -> %s' % (lang, n_tr, n_all, out))


def strings_of(name, data):
    """Parse a packed buffer with the same readers (round-trip check)."""
    global rd
    orig = rd
    rd = lambda n: data if n == name else orig(n)
    try: return strings(name)
    finally: rd = orig


def so_sha1():
    return hashlib.sha1(open(SO, 'rb').read()).hexdigest()


def test():
    for name in ALL:
        d = rd(name)
        assert pack(name, strings(name)) == d, 'identity repack differs: ' + name
    for _, cap, s in so_strings():
        assert len(s) <= cap
    assert fold('¿Qué pasó, niño?') == b'Que paso, nino?'
    assert encode('¡Pasó!') == wide_code(0) + b'Pas}!'
    shown = set()
    for name in ALL:
        for x in strings(name):
            if max(x, default=0) < 0x80: shown |= set(x)  # Korean-only lines are never shown
    for _, _, x in so_strings(): shown |= set(x)
    assert not shown & set(''.join(FONT_ASCII.values()).encode()), 'font slot used by English text'
    assert len(make_font()) == 95 * 9 + 2350 * 13
    print('ok: %d files repack byte-identical, .so sha1 %s' % (len(ALL), so_sha1()))


def mkzip():
    z = os.path.join(ROOT, 'build/destinia_vita_traduccion_ES_PT.zip')
    with zipfile.ZipFile(z, 'w', zipfile.ZIP_DEFLATED) as f:
        for lang in LANG_DIR.values():
            d = os.path.join(OUT, lang)
            for n in sorted(x for x in os.listdir(d) if not x.startswith('._')):  # macOS metadata
                f.write(os.path.join(d, n), 'ux0/data/destinia/assets/%s/%s' % (lang, n))
    print(z)


if __name__ == '__main__':
    cmd = sys.argv[1] if len(sys.argv) > 1 else ''
    if cmd == 'export': export(sys.argv[2])
    elif cmd == 'build': build(sys.argv[2])
    elif cmd == 'test': test()
    elif cmd == 'zip': mkzip()
    else: sys.exit(__doc__)
