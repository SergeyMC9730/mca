"""Integration checks for mca-web realtime tailing. Uses temporary directories only."""
import json
import os
from pathlib import Path
import socket
import struct
import subprocess
import sys
import tempfile
import time
from urllib.parse import urlencode
from urllib.request import urlopen

build = Path(sys.argv[1]).resolve()
ENV = dict(os.environ, MCA_BIND_ADDRESS='127.0.0.1', MCA_REGISTRY_WORD_BYTES='8', TZ='UTC')


def free_port():
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


class Web:
    def __init__(self, cwd, *args):
        self.port = free_port()
        self.proc = subprocess.Popen([build/'mca-web', *args], cwd=cwd,
                                     env=dict(ENV, MCA_PORT=str(self.port)),
                                     stdin=subprocess.PIPE, stdout=subprocess.DEVNULL)
        self.url = f'http://127.0.0.1:{self.port}'
        for _ in range(100):
            if self.proc.poll() is not None:
                raise RuntimeError('mca-web exited before accepting requests')
            try:
                self.json('get_live_info')
                return
            except OSError:
                time.sleep(.03)
        raise RuntimeError('mca-web did not become ready')

    def json(self, endpoint, **params):
        query = '?' + urlencode(params) if params else ''
        with urlopen(self.url + '/api/mca/v1/' + endpoint + query, timeout=4) as r:
            return json.load(r)

    def updates(self, since, **params):
        for _ in range(80):
            result = self.json('get_updates', since=since, **params)
            if result['records'] or result['reset']:
                return result
            time.sleep(.05)
        return result

    def close(self):
        self.proc.communicate(b'\n', timeout=10)


def start_logging(cwd, fmt, prefix):
    log = Path(cwd)/'chat.log'
    log.write_text('\n'.join(prefix) + '\n')
    web = Web(cwd, '--logfile', str(log), '--format', fmt, '--poll-ms', '100')
    return web, log


def test_existing_archive():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root/'output').mkdir()
        (root/'web').mkdir()
        old = '2021-01-01 10:00:00\t@McObot\t(MCS) <OldUser> old message'
        (root/'seed.log').write_text(old + '\n')
        subprocess.run([build/'mca-translator', 'seed.log', 'weechat', '0'], cwd=root,
                       env=ENV, check=True, stdout=subprocess.DEVNULL)
        old_offset = (root/'output/21/01/01/listing.txt').stat().st_size
        (root/'output/players.sqlite3').write_text('stale snapshot index')
        subprocess.run([build/'mca-index-day', root/'output/21/01/01/listing.txt'], check=True)
        (root/'output/database.json').write_text(json.dumps({'banned_players': ['Existing']}))
        web, log = start_logging(root, 'weechat', [old])
        try:
            info = web.json('get_live_info')
            assert info == {'enabled': True, 'cursor': 0}
            assert not (root/'output/players.sqlite3').exists()
            with log.open('a') as f:
                f.write('2021-01-01 10:00:02\t@McObot\t(MCS) <NewUser> hello there\n'
                        '2021-01-01 10:00:03\t@McObot\t(MCS) OldUser was hit with the banhammer\n'
                        '2021-01-01 10:00:04\t@McObot\t(MCS) OldUser has been unbanned')
            updates = web.updates(0, y=21, m=1, d=1)
            assert len(updates['records']) == 2, updates
            first, second = updates['records']
            assert first['message'].startswith('S NewUser 1609495202 hello there')
            assert second['message'].startswith('E OldUser 1609495203 was hit with the banhammer')
            assert second['ban'] == 1
            assert first['id'] == f'21.01.01_{old_offset}'
            assert not (root/'output/21/01/01/listing.txt.pages').exists()

            logs = web.json('get_logs', y=21, m=1, d=1, page=1)
            assert len(logs) == 4 and logs[-1][-1] == second['id']
            assert logs[0] == 'S OldUser 1609495200 old message'
            old_page = web.json('get_user_logs', name='olduser', page=1, sort=0)
            assert len(old_page) == 3, old_page
            assert old_page[0].startswith('S OldUser 1609495200 old message')
            assert old_page[1] == second['message'].rstrip('\n')
            new_page = web.json('get_user_logs', name='newuser', page=1, sort=0)
            assert new_page == [first['message'].rstrip('\n'), [first['id']]]
            meta = json.loads((root/'output/21/01/01/meta.json').read_text())
            assert meta['messages'] == 3 and meta['players'] == ['OldUser', 'NewUser']
            reg = (root/'output/21/01/01/actor_registry.bin').read_bytes()
            pos = 0
            counts = {}
            while pos < len(reg):
                name = reg[pos:pos+128].split(b'\0', 1)[0].decode()
                count = struct.unpack_from('=I', reg, pos+128)[0]
                pos += 132 + count * 16
                counts[name] = counts.get(name, 0) + count
            assert counts == {'olduser': 2, 'newuser': 1}, counts
            assert pos == len(reg)
            bans = json.loads((root/'output/database.json').read_text())['banned_players']
            assert bans == ['Existing', 'OldUser'], bans
            assert web.json('get_updates', since=0, name='newuser')['records'][0]['id'] == first['id']
            assert web.json('get_updates', since=0, y=21, m=1, d=2)['records'] == []
            assert web.json('get_context', mid=first['id']) == 1

            with log.open('a') as f:
                f.write('\n')
            completed = web.updates(updates['cursor'], y=21, m=1, d=1)
            assert len(completed['records']) == 1
            assert 'has been unbanned' in completed['records'][0]['message']
            assert completed['records'][0]['ban'] == -1
            assert json.loads((root/'output/database.json').read_text())['banned_players'] == ['Existing']
            with log.open('a') as f:
                f.write('2021-01-02 00:00:01\t@McObot\t(MCS) <NewUser> next day\n')
            next_day = web.updates(completed['cursor'], y=21, m=1, d=2)
            assert len(next_day['records']) == 1
            assert 'next day' in next_day['records'][0]['message']
            assert (root/'output/21/01/02/listing.txt').is_file()
        finally:
            web.close()


def test_formats():
    cases = [
        ('weechat', ['2026-12-26 10:00:00\t@McObot\t(MCS) <Old> old'],
         ['2026-12-26 10:00:01\t@McObot\t(MCS) <A> new']),
        ('irssi', ['--- Log opened Wed Jun 05 18:23:31 2013',
                   '--- Day changed Sun Jun 09 2013', '19:00 <@McObot> (MCS) <Old> old'],
         ['12:00 <@McObot> (MCS) <A> new']),
        ('znc', ['--- DAY CHANGED TO: 2017-03-12 ---', '[05:30:44] <McObot> (MCS) <Old> old'],
         ['[05:30:45] <McObot> (MCS) <A> new']),
        ('znc-b', ['--- DAY CHANGED Mon, 01 May 2022 13:26:41 GMT ---',
                   '[11:26:41] <McObot> (MCS) <Old> old'],
         ['[11:26:45] <McObot> (MCS) <A> new']),
    ]
    for fmt, prefix, appended in cases:
        with tempfile.TemporaryDirectory() as expected_tmp, tempfile.TemporaryDirectory() as server_tmp:
            exp = Path(expected_tmp)
            full = exp/'full.log'
            full.write_text('\n'.join(prefix + appended) + '\n')
            subprocess.run([build/'mca-translator', str(full), fmt, '0'], cwd=exp,
                           env=ENV, check=True, stdout=subprocess.DEVNULL)
            expected = []
            for line_file in sorted((exp/'output').glob('*/*/*/listing.txt')):
                expected += line_file.read_text().splitlines()
            assert len(expected) == 2, (fmt, expected)
            runtime = Path(server_tmp)
            (runtime/'output').mkdir()
            (runtime/'web').mkdir()
            web, log = start_logging(runtime, fmt, prefix)
            try:
                with log.open('a') as f:
                    f.write('\n'.join(appended) + '\n')
                result = web.updates(0)
                assert len(result['records']) == 1, (fmt, result)
                assert result['records'][0]['message'].rstrip('\n') == expected[-1], (
                    fmt, result['records'][0]['message'], expected[-1])
            finally:
                web.close()


def test_disabled_and_rotation():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root/'output').mkdir()
        (root/'web').mkdir()
        web = Web(root)
        try:
            assert web.json('get_live_info') == {'enabled': False, 'cursor': 0}
            assert web.json('get_updates', since=0)['enabled'] is False
        finally:
            web.close()
        web, log = start_logging(root, 'weechat', ['2026-01-01 00:00:00\t@McObot\t(MCS) <Old> x'])
        try:
            replacement = root/'rotated.log'
            replacement.write_text('2026-01-01 00:00:05\t@McObot\t(MCS) <Rotated> after rotate\n')
            os.replace(replacement, log)
            result = web.updates(0, y=26, m=1, d=1)
            assert len(result['records']) == 1
            assert 'Rotated' in result['records'][0]['message'], result
        finally:
            web.close()


def test_translator_position_resume():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root/'web').mkdir()
        log = root/'source.log'
        first = '2025-02-01 09:00:00\t@McObot\t(MCS) <One> first'
        second = '2025-02-01 09:00:01\t@McObot\t(MCS) <Two> second'
        third = '2025-02-01 09:00:02\t@McObot\t(MCS) <Three> third'
        log.write_text(first + '\n')
        subprocess.run([build/'mca-translator', 'source.log', 'weechat', '0'], cwd=root,
                       env=ENV, check=True, stdout=subprocess.DEVNULL)
        key = str(log.resolve())
        def saved_position():
            db = json.loads((root/'output/database.json').read_text())
            return db['logfiles'][key]
        assert saved_position() == len(log.read_bytes())
        with log.open('a') as f:
            f.write(second + '\n')
        web = Web(root, '--logfile', 'source.log', '--format', 'weechat', '--poll-ms', '100')
        try:
            result = web.updates(0, y=25, m=2, d=1)
            assert len(result['records']) == 1, result
            assert result['records'][0]['message'].startswith('S Two ') and result['records'][0]['message'].rstrip().endswith(' second')
            for _ in range(40):
                if saved_position() == len(log.read_bytes()):
                    break
                time.sleep(.05)
            assert saved_position() == len(log.read_bytes())
            listing = root/'output/25/02/01/listing.txt'
            assert len(listing.read_text().splitlines()) == 2
        finally:
            web.close()
        moved = root/'moved'
        moved.mkdir()
        log = log.rename(moved/'source.log')
        with log.open('a') as f:
            f.write(third + '\n')
        web = Web(root, '--logfile', str(log), '--format', 'weechat', '--poll-ms', '100')
        try:
            result = web.updates(0, y=25, m=2, d=1)
            assert len(result['records']) == 1, result
            assert result['records'][0]['message'].startswith('S Three ') and result['records'][0]['message'].rstrip().endswith(' third')
            listing = root/'output/25/02/01/listing.txt'
            assert len(listing.read_text().splitlines()) == 3
            for _ in range(40):
                if saved_position() == len(log.read_bytes()):
                    break
                time.sleep(.05)
            assert saved_position() == len(log.read_bytes())
        finally:
            web.close()


def test_batch_paging():
    with tempfile.TemporaryDirectory() as tmp:
        root = Path(tmp)
        (root/'output').mkdir()
        (root/'web').mkdir()
        web, log = start_logging(root, 'weechat', ['2026-03-04 00:00:00\t@McObot\t(MCS) <Old> ignored'])
        try:
            with log.open('a') as f:
                for i in range(250):
                    f.write(f'2026-03-04 00:01:{i % 60:02d}\t@McObot\t(MCS) <Burst> message-{i:03d}\n')
            first = web.updates(0, y=26, m=3, d=4)
            assert len(first['records']) == 200, len(first['records'])
            assert first['cursor'] == 200
            second = web.updates(first['cursor'], y=26, m=3, d=4)
            assert len(second['records']) == 50, len(second['records'])
            assert second['cursor'] == 250
            records = first['records'] + second['records']
            for i, rec in enumerate(records):
                assert rec['message'].rstrip('\n').endswith(f' message-{i:03d}'), (i, rec)
            assert len((root/'output/26/03/04/listing.txt').read_text().splitlines()) == 250
            meta = json.loads((root/'output/26/03/04/meta.json').read_text())
            assert meta['messages'] == 250 and meta['players'] == ['Burst']
            page3 = web.json('get_logs', y=26, m=3, d=4, page=3)
            assert len(page3) == 51 and page3[49].endswith('message-249')
        finally:
            web.close()


test_existing_archive()
test_formats()
test_disabled_and_rotation()
test_translator_position_resume()
test_batch_paging()
print('realtime checks passed')
