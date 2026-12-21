"""Rebuild the common game resources from the supplied originals."""
from pathlib import Path
from zipfile import ZipFile, ZIP_DEFLATED
import argparse
from bridge import bridge
from tissou import PACK, ROOT

parser=argparse.ArgumentParser()
parser.add_argument('--undead',type=Path,required=True)
parser.add_argument('--awareness',type=Path,required=True)
parser.add_argument('--actions',type=Path,required=True)
args=parser.parse_args()
with ZipFile(args.undead) as un, ZipFile(args.awareness) as za, ZipFile(args.actions) as actions, ZipFile(PACK) as tzp:
    scream=un.read('assets/undeadnights/sounds/horde_scream.ogg')
    blood=za.read('assets/zombieawareness/textures/entities/bloodx64.png')
    assert scream.startswith(b'OggS') and blood.startswith(b'\x89PNG')
    with ZipFile(ROOT/'integration.zip','w',compression=ZIP_DEFLATED) as z:
        bridge(actions,tzp,z)
        z.writestr('resource_packs/ua_effects/textures/ua/bloodx64.png',blood)
        z.writestr('resource_packs/ua_effects/sounds/ua/horde_scream.ogg',scream)
