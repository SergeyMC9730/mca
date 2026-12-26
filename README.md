# MinecraftOnline Chat Archive

MCA is a small C toolkit for importing MinecraftOnline IRC chat logs, browsing them in a browser, and searching them from the command line. It is designed to work with large day-partitioned archives and to remain practical on slow storage and low-end ARM boards.

The project contains three main components:

- **`mca-translator`** parses WeeChat, IRSSI, ZNC, or ZNC-b IRC logs into the archive format.
- **`mca-web`** serves the static website and JSON API, and can tail a live logfile and update the archive in realtime.
- **`mca-search`** prints dates on which a player was seen, or that player's archived messages.

Optional tools build faster lookup indexes over an existing archive. The implementation is C (with a small amount of C++ configuration for cJSON) and uses Boost Software License 1.0.

## Build

Requirements:

- CMake 3.26 or newer and a C/C++ compiler
- libmicrohttpd development headers
- cJSON: either the `ext/cJSON` submodule or system `libcjson` development files found through pkg-config
- SQLite 3.24+ development files for archive-wide player indexing (optional)
- Python 3.9+ for integration tests (optional)
- Node.js for frontend logic tests (optional)

On a fresh checkout, initialize the cJSON submodule if it is not already present:

```sh
git submodule update --init --recursive
```

Build and test:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

To build without SQLite player-index support:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DMCA_PLAYER_INDEX=OFF
```

## Run

Run readers from a directory containing `output/` (the archive) and `web/` (the static site). For example, from the repository root after building into `build/`:

```sh
MCA_WEB_WORKERS=2 build/mca-web
```

`mca-web` listens on IPv4 port `8888` by default. Relevant environment variables:

| Variable | Default | Purpose |
|---|---:|---|
| `MCA_PORT` | `8888` | HTTP port |
| `MCA_BIND_ADDRESS` | all IPv4 interfaces | Bind address, e.g. `127.0.0.1` |
| `MCA_WEB_WORKERS` | `2` | libmicrohttpd worker pool size |
| `MCA_REGISTRY_WORD_BYTES` | native `sizeof(unsigned long)` | Registry reference width: `4` or `8` |

For a 64-bit desktop archive served from a 32-bit ARM board, set `MCA_REGISTRY_WORD_BYTES=8` for both `mca-web` and `mca-search`. Use `4` for registries originally written on 32-bit ARM.

### Import logs

Import one logfile:

```sh
build/mca-translator chat.log weechat 0
build/mca-translator chat.log weechat 0 /path/to/archive
build/mca-translator --output /path/to/archive --timezone 0 chat.log weechat
```

Arguments are logfile, format (`weechat`, `irssi`, `znc`, `znc-b`), optional source
timezone offset in hours (`-24..24`, default `0`), and optional output directory
(default `output`). The supporting IRC prefix in the log must match what the parser
expects. Options include `-o/--output DIR`, `-t/--timezone HOURS`, `--dst`, and
`-h/--help`.

A map file can import multiple sources, ranges, timezones, and destinations; see
`log_map_example.json`:

```sh
build/mca-translator log_map.json
build/mca-translator log_map.json /path/to/archive
build/mca-translator --map log_map.json --output /path/to/archive
```

A trailing output directory or `--output` overrides the map file's `destination`.

The translator records the next unread byte position for each source in `output/database.json` under `logfiles`.

### Search from the CLI

```sh
build/mca-search PlayerName seen
build/mca-search PlayerName messages
```

`seen` prints the archived dates for that player. `messages` prints their messages, oldest first.

### Realtime updates

Start the web server with a source logfile and format:

```sh
build/mca-web --logfile /path/to/chat.log --format weechat
# shorthand:
build/mca-web /path/to/chat.log weechat
```

Optional flags: `--timezone HOURS`, `--dst`, `--poll-ms N` (default 1000, minimum 100).

The server checks `output/database.json` for the source's saved byte position and imports complete lines beginning there. If no position exists, it starts at the current end of the file. As it commits lines it updates the saved position, so a restart does not duplicate previously processed messages. Live appends update the daily listing, actor registry, metadata, and ban entries.

The website exposes a **Live updates** checkbox that is off by default. Polling begins only after a visitor enables it. Live records are appended to the current date/player view when ordering allows; message IDs are deduplicated and ban changes are reflected. Live mode is a single-writer mode; do not run the translator into the same `output/` while `mca-web` is tailing it.

See [SBC.md](SBC.md) for realtime caveats, index building, low-memory deployment, and board-specific notes.

## Archive format

Archives are directory trees under `output/`:

```text
output/
  database.json                  bans and per-source read positions
  YY/MM/DD/
    listing.txt                  one chat/event record per line
    actor_registry.bin           player -> records in listing.txt
    meta.json                    day message count and player names
    listing.txt.pages            optional 100-row page-offset index
  players.sqlite3                optional snapshot player/day index
```

Records in `listing.txt` use UTC Unix timestamps:

```text
S <player> <unix_timestamp> <chat text>
E <player> <unix_timestamp> <server event text>
```

Web message IDs are `<YY>.<MM>.<DD>_<byte-offset-in-listing>`. They are tied to the listing bytes, so do not rewrite or insert earlier records into an existing listing without accepting that old IDs may move.

`actor_registry.bin` contains fixed-size player-name blocks (128 bytes), a native 32-bit message count, and offset/length pairs in the configured registry word width. This width is machine-dependent unless `MCA_REGISTRY_WORD_BYTES` is set, so do not assume archives are portable between 32-bit and 64-bit machines by default.

`database.json` holds `banned_players` and `logfiles`. Source positions are keyed by canonical absolute path; moved sources can still match a single saved entry with the same basename.

## Indexes

Optional derived indexes accelerate queries over an archive snapshot:

```sh
# One day's page-offset sidecar
build/mca-index-day output/21/01/01/listing.txt

# All day sidecars
find output -name listing.txt -type f -exec build/mca-index-day {} +

# Archive-wide player/day index (SQLite)
build/mca-index-players output
```

Readers fall back to scanning when indexes are absent or stale. The day sidecar includes file size and mtime in its header and is ignored when those no longer match. Build the SQLite player index only after imports finish; live mode removes it on startup and day writes remove the changed day's page sidecar.

## Source layout

| Path | Contents |
|---|---|
| `src/translator/` | IRC scripts parser, archive importer, and log-map application |
| `src/web/` | HTTP server, API handlers, archive read locks, live tailer and archive appender |
| `src/search/` | CLI player search |
| `src/shared/` | Archive readers, optional indexes, filesystem/string/array helpers |
| `src/index-day/`, `src/index-players/` | Derived-index builders |
| `web/` | Static HTML, CSS, translations, and browser logic (no bundler) |
| `tests/` | Unit, integration, and frontend-harness tests |

## API overview

The browser UI uses `/api/mca/v1/` endpoints such as `get_logs`, `get_user_logs`, `get_context`, `get_record`, `get_live_info`, and `get_updates`. `get_live_info` reports whether the server has realtime tailing enabled and the current update cursor. `get_updates` returns recent records since a cursor, optionally filtered by day (`y`, `m`, `d`) or player (`name`).

## License

Distributed under the Boost Software License, Version 1.0. See `LICENSE.txt`.
