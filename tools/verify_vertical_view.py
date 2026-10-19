"""Verify drawing seams against the supported private retail ROM."""
from pathlib import Path
import argparse,hashlib,json,re,struct,tomllib
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--rom',type=Path,required=True)
p.add_argument('--usa',action='store_true')
a=p.parse_args()
root=Path(__file__).resolve().parents[1]
title=json.loads((root/'release.json').read_text())['title']
config=root/('game-usa.toml' if title==1 and a.usa else 'game.toml')
expected=('d842afa7dd1e84de08addb94a51506f1bcafd551' if a.usa else 'eb00f101af23d728075ac2117e27ecd8a4b4c3e9') if title==1 else {2:'7bcd6a07af7c894746fa28073fe0c0e34408022d',3:'30db467effa5014806d42db57e2299398a51355b'}[title]
rom=a.rom.read_bytes();assert hashlib.sha1(rom).hexdigest()==expected
allowed={s['addr'] for s in tomllib.loads(config.read_text())['thumb_alu_immediate_override']}
sites=re.findall(r'\{(0x[0-9A-F]+), (\d+), Kind::\w+, (0x[0-9A-F]+)\}',(root/'src/vertical_view.h').read_text())
for address,original,opcode in sites:
    pc=int(address,16);op=int(opcode,16)
    assert pc in allowed and struct.unpack_from('<H',rom,pc-0x08000000)[0]==op
    assert op&255==int(original)
assert len(sites)==(11 if title==3 else 10)
print(json.dumps(dict(title=title,rom_sha1=expected,guarded_vertical_sites=len(sites),passed=True)))
