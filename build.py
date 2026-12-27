#!/usr/bin/env python3
"""Builds pocket-groovling.rfm1. Needs only clang and wasm-ld with the wasm32 target (LLVM, or the Android NDK 27 or newer).
usage: build.py <folder with clang and wasm-ld> <out.rfm1> [--no-pictures] [--small] [--define=LEAN] [--source=address@commit]
small: the way a device needs it, the picture in stripes and the drawings ready in the program; also counts the memory
LEAN: less spare memory, for a player that is known to need less"""
import json, os, re, subprocess, sys, tempfile
if len(sys.argv) < 3: sys.exit(__doc__)
here = os.path.dirname(os.path.abspath(__file__)); tools, out = sys.argv[1], sys.argv[2]; plain, small = '--no-pictures' in sys.argv, '--small' in sys.argv
exe = '.exe' if os.name == 'nt' else ''
ID, NAME = 'pocket_groovling', 'Pocket Groovling'      # a changed version gets its own name here, see LICENSE-ART
VERSION, LICENCE = '1.0.3', 'MIT' if plain else 'MIT AND LicenseRef-Groovlings-Art'
SOURCE = next((a[9:] for a in sys.argv if a.startswith('--source=')), 'https://example.invalid/fmm/pocket-groovling@0000000')      # where exactly this source is public: address@commit
MANIFEST = {"rfm1": 1, "abi": 6, "id": ID, "name": NAME, "version": VERSION, "license": LICENCE, "source_url": SOURCE, "authors": ["FMM (FindUs Makes Music)"], "wants": ["rd1"], "built_by": "build.py of this source, clang"}
CREDITS = NAME + ' by FMM (FindUs Makes Music), findusmakesmusic.org. Findi, Melo, Badum and Effi sing and drum for you.'
SAYS = [f'-DID="{ID}"', f'-DNAME="{NAME}"', f'-DCREDITS="{CREDITS}"', f'-DVERSION="{VERSION}"', f'-DLICENCE="{LICENCE}"', f'-DSOURCE_URL="{SOURCE}"']
with tempfile.TemporaryDirectory() as t:
    objects = []
    source = os.path.join(here, 'src')
    if small:                                       # unpack the drawings here, not on the device
        c = open(os.path.join(source, 'sprites.c'), encoding='utf-8').read(); cuts = re.findall(r'\{\s*(\d+),\s*(\d+),\s*-?\d+,\s*-?\d+,\s*(\d+)\s*\}', c[c.index('cuts['):]); i = c.index('packed['); packed = [int(v, 0) for v in re.findall(r'0x[0-9a-fA-F]+|\d+', c[c.index('{', i):c.index('}', i)])]
        flat = bytearray()
        for w, h, at in cuts:
            left, at = int(w) * int(h), int(at)
            while left > 0: n = min(left, packed[at]); flat += bytes([packed[at + 1]]) * n; left -= n; at += 2
        with open(os.path.join(t, 'pixels.c'), 'w') as f: f.write('#include <stdint.h>\nextern const uint8_t pixels[]; const uint8_t pixels[] = {' + ','.join(map(str, flat)) + '};')
    for name in ['band.c', 'beat.c', 'rfm1.c'] + (['stage_none.c'] if plain else ['stage.c', 'sprites.c'] + (['pixels.c'] if small else [])):
        o = os.path.join(t, name + '.o'); objects.append(o)
        subprocess.run([os.path.join(tools, 'clang' + exe), '--target=wasm32', '-mcpu=mvp', '-msign-ext', '-mnontrapping-fptoint', '-mmutable-globals', '-O2', '-ffast-math', '-ffp-contract=off', '-fno-math-errno', *SAYS, '-nostdlib', '-ffreestanding',
                        '-Wall', '-Wextra', '-Werror', '-mbulk-memory', '-fno-strict-aliasing', *(['-DSMALL'] if small else []), *['-D' + a[9:] for a in sys.argv if a.startswith('--define=')], '-c', os.path.join(t if name == 'pixels.c' else source, name), '-o', o], check=True)
    if small:                                       # counted for a small ARM chip with a unit for decimal numbers; an example, not the chip of the FM-1
        total = [0, 0, 0]
        for name in ['band.c', 'beat.c', 'rfm1.c', 'stage.c', 'sprites.c', 'pixels.c']:
            o = os.path.join(t, name + '.arm.o')
            subprocess.run([os.path.join(tools, 'clang' + exe), '--target=thumbv7em-none-eabihf', '-mcpu=cortex-m4', '-O2', '-ffast-math', '-ffreestanding', '-w', '-DSMALL', '-I', source, '-c', os.path.join(t if name == 'pixels.c' else source, name), '-o', o], check=True)
            text, data, bss = map(int, subprocess.run([os.path.join(tools, 'llvm-size' + exe), o], capture_output=True, text=True, check=True).stdout.splitlines()[1].split()[:3])
            if name == 'sprites.c': text -= len(packed)         # not needed when the drawings are unpacked
            if name == 'rfm1.c': bss -= 240 * 240 * 2 + 4096    # the picture and the spare memory for a player
            print(f'{name:10} program {text:7}  memory {data + bss:6}'); total = [total[0] + text + data, total[1] + data + bss, 0]
        print(f'together   program {total[0]:7}  memory {total[1]:6}')
    wasm = os.path.join(t, 'out.wasm'); pages = 24 if small or '--define=LEAN' in sys.argv else 128      # 8 MiB, as most players expect
    subprocess.run([os.path.join(tools, 'wasm-ld' + exe), '--no-entry', '--strip-all', '--gc-sections', '--export-table', f'--initial-memory={pages * 65536}', f'--max-memory={pages * 65536}', '-z', 'stack-size=32768', '-o', wasm, *objects], check=True)
    code = open(wasm, 'rb').read()
def size(n):
    b = bytearray()
    while True:
        b.append(n & 127 | (128 if n > 127 else 0)); n >>= 7
        if not n: return bytes(b)
def card(name, text): body = size(len(name)) + name.encode() + text.encode(); return b'\0' + size(len(body)) + body
def licence(first, name): return first + open(os.path.join(here, name), encoding='utf-8').read()
if pages % 16 == 0: MANIFEST['memory_mib'] = pages // 16
cards = card('rfm1', json.dumps(MANIFEST, separators=(',', ':'))) + card('rfm1.credits', CREDITS) + card('rfm1.license.0', licence('', 'LICENSE')) + (b'' if plain else card('rfm1.license.1', licence('Groovlings Art\n', 'LICENSE-ART')))
open(out, 'wb').write(code + cards); print(os.path.basename(out), os.path.getsize(out), 'bytes')
