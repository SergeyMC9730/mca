"""Run with python3 -I tests/archive_http.py BUILD_DIR [real day directory].
Only a temporary copy is served, on loopback. No archive names or text are logged.
"""
import collections
import json
import os
from pathlib import Path
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import time
from urllib.parse import urlencode
from urllib.request import urlopen

build = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    day = root / 'output/21/01/01'
    day.mkdir(parents=True)
    listing = day / 'listing.txt'
    reg = day / 'actor_registry.bin'
    if len(sys.argv) > 2:
        for f in (listing, reg):
            shutil.copyfile(Path(sys.argv[2]) / f.name, f)
    else:
        rows = [f'S Player {i} hello\n'.encode() for i in range(301)]
        listing.write_bytes(b''.join(rows))
        off = 0
        with reg.open('wb') as f:
            f.write(struct.pack('<128sI', b'player', len(rows)))
            for row in rows:
                f.write(struct.pack('<QQ', off, len(row)))
                off += len(row)
    data = listing.read_bytes().splitlines(keepends=True)
    starts = []
    by_name = collections.defaultdict(list)
    offset = 0
    for row in data:
        starts.append(offset)
        parts = row.split(b' ', 2)
        if len(parts) == 3 and parts[1].isalnum():
            by_name[parts[1].lower()].append((offset, row))
        offset += len(row)
    actor = max(by_name, key=lambda key: len(by_name[key])).decode('ascii')
    expected = by_name[actor.encode()]
    def text(row):
        return row.removesuffix(b'\n').decode('utf-8')
    def mid(off):
        return f'21.01.01_{off}'
    env = dict(os.environ, MCA_REGISTRY_WORD_BYTES='8', MCA_BIND_ADDRESS='127.0.0.1')
    lines = subprocess.check_output([build / 'mca-search', actor, 'messages'], cwd=root, env=env)
    assert lines.splitlines() == [row.rstrip(b'\n') for _, row in expected]
    with socket.socket() as probe:
        probe.bind(('127.0.0.1', 0))
        port = probe.getsockname()[1]
    web = root/'web'
    web.mkdir()
    asset = bytes(range(256))*1024
    (web/'test.png').write_bytes(asset)
    url = f'http://127.0.0.1:{port}'
    proc = subprocess.Popen([build / 'mca-web'], cwd=root, env=dict(env, MCA_PORT=str(port)),
                            stdin=subprocess.PIPE, stdout=subprocess.DEVNULL)
    def api(endpoint, **args):
        with urlopen(url+'/api/mca/v1/'+endpoint+'?'+urlencode(args), timeout=5) as response:
            return json.load(response)
    try:
        for _ in range(100):
            if proc.poll() is not None:
                raise RuntimeError('web daemon exited before test')
            try:
                with socket.create_connection(('127.0.0.1', port), timeout=.1):
                    break
            except OSError:
                time.sleep(.02)
        with urlopen(url+'/test.png', timeout=5) as response:
            assert response.read() == asset
        for indexed in (False, True):
            if indexed:
                subprocess.run([build/'mca-index-day', listing], check=True)
            for page in sorted({1, 2, (len(data)+99)//100, (len(data)+99)//100+1}):
                sl = slice(100*(page-1), 100*page)
                assert api('get_logs', y=21,m=1,d=1,page=page) == [text(row) for row in data[sl]]+[[mid(i) for i in starts[sl]]]
            for i in (0, 99, 100, len(data)-1):
                assert api('get_context',mid=mid(starts[i])) == i//100+1
            assert api('get_context',mid=mid(starts[100]+1)) == -1
        for use_players_index in (False, True):
            if use_players_index:
                indexer = build / 'mca-index-players'
                if not indexer.exists():
                    break
                subprocess.run([indexer, root/'output'], env=env, check=True)
            for order in (None, 1, 2):
                params = {} if order is None else {'sort': order}
                pairs = expected[::-1] if order==1 else expected
                for page in (1, 2):
                    selected = pairs[100*(page-1):100*page]
                    assert api('get_user_logs',name=actor.upper(),page=page,**params) == [text(r) for _, r in selected]+[[mid(i) for i, _ in selected]]
    finally:
        proc.communicate(b'\n', timeout=10)
    print(f'CLI and HTTP checks passed ({len(data)} rows, index off/on)')
