"""Translator CLI accepts legacy positional arguments, options, and output overrides."""
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

build = Path(sys.argv[1]).resolve()
translator = build / 'mca-translator'

with tempfile.TemporaryDirectory() as tmp:
    root = Path(tmp)
    log = root / 'chat.log'
    log.write_text('2021-01-01 12:00:00\t@McObot\t(MCS) <A> hello\n')
    env = dict(os.environ, TZ='UTC')
    env.pop('MCA_REGISTRY_WORD_BYTES', None)

    def run(*args, cwd=root):
        return subprocess.run([translator, *map(str, args)], cwd=cwd, env=env,
                              capture_output=True, text=True)

    result = run('--help')
    assert result.returncode == 0 and 'usage: mca-translator' in result.stdout
    for args in [(), ('chat.log',), ('chat.log', 'bogus'), ('chat.log', 'weechat', 'x'),
                 ('chat.log', 'weechat', '25'), ('--unknown',),
                 ('chat.log', 'weechat', '0', 'one', 'extra'),
                 ('--map',),
                 ('--output=', 'chat.log', 'weechat')]:
        result = run(*args)
        assert result.returncode == 2, (args, result.returncode, result.stderr)

    positional = root / 'positional'
    result = run('chat.log', 'weechat', '-5', positional)
    assert result.returncode == 0, result.stderr
    row = (positional / '21/01/01/listing.txt').read_text()
    assert row == 'S A 1609520400 hello\n', row
    base_row = 'S A 1609502400 hello\n'

    option = root / 'option'
    result = run('--output=' + str(option), '--timezone', '-5', 'chat.log', 'weechat')
    assert result.returncode == 0, result.stderr
    assert (option / '21/01/01/listing.txt').read_text() == row

    short = root / 'short'
    result = run('-t-5', 'chat.log', 'weechat')  # -t-5 is not an option: rejected
    assert result.returncode == 2
    result = run('-o', short, '-t', '-5', 'chat.log', 'weechat')
    assert result.returncode == 0, result.stderr
    assert (short / '21/01/01/listing.txt').read_text() == row

    map_file = root / 'log_map.json'
    map_file.write_text(json.dumps({
        'destination': 'mapdest',
        'mapping': [{'file': str(log), 'format': 'weechat'}],
    }))
    result = run(map_file)
    assert result.returncode == 0, result.stderr
    assert (root / 'mapdest/21/01/01/listing.txt').read_text() == base_row

    override = root / 'override'
    result = run('log_map.json', override)
    assert result.returncode == 0, result.stderr
    assert (override / '21/01/01/listing.txt').read_text() == base_row
    assert json.loads((override / 'database.json').read_text())['logfiles']

    map_option = root / 'mapopt'
    result = run('--map=' + str(map_file), '--output', map_option)
    assert result.returncode == 0, result.stderr
    assert (map_option / '21/01/01/listing.txt').read_text() == base_row

    renamed = root / 'mapping.json'
    renamed.write_text(map_file.read_text())
    result = run(renamed, '--output', root / 'renamed-out')
    assert result.returncode == 0, result.stderr
    assert (root / 'renamed-out/21/01/01/listing.txt').read_text() == base_row

    trailing = root / 'trailing'
    result = run('chat.log', 'weechat', '0', '--output', trailing)
    assert result.returncode == 0, result.stderr
    assert (trailing / '21/01/01/listing.txt').read_text() == base_row

    for args in [('--map', map_file, '--timezone', '0'),
                 ('--map', map_file, '--dst'),
                 ('--map', map_file, '--map', map_file),
                 ('--output', 'one', '--output', 'two', 'chat.log', 'weechat'),
                 ('chat.log', 'weechat', '0', '--timezone', '0'),
                 ('chat.log', 'weechat', '0', 'one', '--output', 'two')]:
        result = run(*args)
        assert result.returncode == 2, (args, result.returncode, result.stderr)
