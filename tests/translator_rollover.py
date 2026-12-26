"""A same-day-of-month rollover followed by EOF must publish both registries."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

build = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    (root/'test.log').write_text('2021-01-01 12:00:00\t@McObot\t(MCS) <A> one\n'
                                 '2021-02-01 12:00:00\t@McObot\t(MCS) <A> two')
    env = dict(os.environ, TZ='UTC')
    env.pop('MCA_REGISTRY_WORD_BYTES', None)
    subprocess.run([build/'mca-translator', 'test.log', 'weechat', '0'], cwd=root, env=env, check=True)
    assert not (root/'output/-100').exists()
    expected = []
    for month, msg in [('01', 'one'), ('02', 'two')]:
        day = root/'output/21'/month/'01'
        assert json.loads((day/'meta.json').read_text())['messages'] == 1
        row = (day/'listing.txt').read_bytes()
        assert row.startswith(b'S A ') and row.endswith(b' '+msg.encode()+b'\n')
        expected.append(row)
    assert subprocess.check_output([build/'mca-search', 'A', 'messages'], cwd=root, env=env) == b''.join(expected)
