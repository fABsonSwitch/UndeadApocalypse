"""Extract only the matching TACZ public header set for compilation."""
from pathlib import Path, PurePosixPath
from zipfile import ZipFile
import sys

root = Path('build/TACZ/include')
with ZipFile(sys.argv[1]) as archive:
    prefix='TACZ-Bedrock-1.2.0-beta.3/include/'
    files=[n for n in archive.namelist() if n.startswith(prefix) and n.endswith('.h')]
    if prefix+'tacz/api/event/common/GunFirePostEvent.h' not in files:
        raise ValueError('Expected the v1.2.0-beta.3 source archive')
    for name in files:
        path=PurePosixPath(name[len(prefix):])
        if any(not all(c.isalnum() or c in '._-' for c in p) or p=='..' for p in path.parts):
            raise ValueError(name)
        dest=root.joinpath(*path.parts)
        dest.parent.mkdir(parents=True,exist_ok=True)
        dest.write_bytes(archive.read(name))
