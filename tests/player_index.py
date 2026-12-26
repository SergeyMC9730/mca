"""Test archive-wide lookup, including reads which must not touch daily files."""
import os
from pathlib import Path
import struct
import subprocess
import sys
import tempfile

build = Path(sys.argv[1]).resolve()
with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp) / 'output'
    env = dict(os.environ, MCA_REGISTRY_WORD_BYTES='4')
    def run(cmd, *args, ok=True, auto=False):
        settings = env.copy()
        if auto:
            settings.pop('MCA_REGISTRY_WORD_BYTES')
        result = subprocess.run([build / cmd, *args], cwd=tmp, env=settings, capture_output=True)
        assert (result.returncode == 0) == ok, (cmd, result.stderr)
        return result.stdout

    for date in ('22/03/02', '21/01/15', '22/03/01'):
        day = root / date
        day.mkdir(parents=True)
        rows = [f'S Player 1 {date}-{i}\n'.encode() for i in range(3)]
        (day/'listing.txt').write_bytes(b''.join(rows))
        with (day/'actor_registry.bin').open('wb') as f:
            for name, offsets in [(b'player', (0, 2)), (b'PLAYER', (1,)), (b'idle', ())]:
                f.write(struct.pack('=128sI', name, len(offsets)))
                for i in offsets:
                    f.write(struct.pack('=II', sum(map(len, rows[:i])), len(rows[i])))
    queries = [(name, mode) for name in ('Player', 'absent', 'idle') for mode in ('seen', 'messages')]
    baseline = {q: run('mca-search', *q) for q in queries}
    run('mca-index-players', root)
    for q in queries:
        assert run('mca-search', *q, auto=True) == baseline[q]

    # A broken registry in a new day must not be published over a good snapshot.
    db = root / 'players.sqlite3'
    original = db.read_bytes()
    bad = root / '23/01/01/actor_registry.bin'
    bad.parent.mkdir(parents=True)
    bad.write_bytes(b'broken')
    run('mca-index-players', root, ok=False)
    assert db.read_bytes() == original
    bad.unlink()
    # The scanner understands old CLI-only files; the builder must not silently omit them.
    old = bad.parent / 'actors/player.bin'
    old.parent.mkdir()
    old.touch()
    run('mca-index-players', root, ok=False)
    assert db.read_bytes() == original
    old.unlink()

    for path in root.glob('*/*/*/actor_registry.bin'):
        path.write_bytes(b'broken')
    # Force a detectable failure if either lookup consults even one daily registry.
    assert run('mca-search', 'Player', 'seen') == baseline['Player', 'seen']
    assert run('mca-search', 'absent', 'messages') == b''
    run('mca-search', 'Player', 'messages', ok=False)

    (Path(tmp)/'one.log').write_text('2023-04-05 12:00:00\t@McObot\t(MCS) <B> hello\n')
    run('mca-translator', 'one.log', 'weechat', '0')
    assert not db.exists(), 'writer must invalidate a snapshot index'
