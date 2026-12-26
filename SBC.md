# Running MCA on a small board

Build and run the regression tests on a host with libmicrohttpd development headers and either the cJSON submodule or system `libcjson` development package:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j2
ctest --test-dir build --output-on-failure
```

For the default build, install SQLite 3.24+ development headers as well. To build without archive-wide player indexing, configure with `-DMCA_PLAYER_INDEX=OFF`; both readers will use daily registry scans.

`mca-search` and `mca-web` expect `output/` under their **working directory**. `mca-web` also serves the existing `web/` directory. There is no need to import new IRC logs to use either reader.

## Optional: fast day pages on existing data

On a staging copy, index one day to try it:

```sh
build/mca-index-day /path/to/staging/output/21/01/01/listing.txt
```

For a whole snapshot, use `find /path/to/staging/output -name listing.txt -type f -exec build/mca-index-day {} +`. The tool reads each listing once and writes `listing.txt.pages` beside it by temporary file + rename. It does not alter the listing or its message IDs. Each sidecar uses 32 bytes plus 8 bytes per group of 100 rows (plus filesystem allocation). Index after importing and before publishing the snapshot. The translator itself does not create sidecars.

Reads fall back to scanning the listing when the sidecar is missing or its version, file size, or listing modification time doesn't match. Preserve listing modification times when copying a snapshot (e.g. `rsync -a`), or rebuild sidecars at the destination. Reindex if you rewrite a listing while preserving both its byte size and its timestamp. Deploy consistent snapshots rather than modifying a day while it is being served. Removing a sidecar disables the optimization for that day.

## Archive-wide player lookup

After the translator has finished, build the index **on the staging snapshot**, not while importing or serving a mutable tree:

```sh
MCA_REGISTRY_WORD_BYTES=8 build/mca-index-players /path/to/staging/output
```

This creates `output/players.sqlite3`. Copy it with the listings and registries. It contains player names, dates and counts, not chat text. Treat it as archive data and give the service account read permission. Both readers use it automatically: a missing player opens no daily registry; `seen` uses the index alone; message pages read registries and listings only for days contributing rows. Day-page sidecars are independent. With a player index, registry width comes from the index unless an explicit override is supplied (it must agree).

The builder reads daily registry headers and atomically replaces the previous index only on success. A day with only old per-player files is not indexable: use the scanner or regenerate it. The translator invalidates the index before writing a day. **External edits, deletions or merges do not invalidate it**: remove the old index before changing the staging tree, build it again afterward, then deploy the complete snapshot. Do not overlay new days onto a live indexed tree. A missing index falls back to scanning; an unreadable or incompatible index fails the query instead of silently returning partial results.

## Realtime updates

Run `mca-web` with a growing logfile and its parser format:

```sh
MCA_REGISTRY_WORD_BYTES=8 mca-web --logfile /path/to/chat.log --format weechat
# Equivalent shorthand: mca-web /path/to/chat.log weechat
```

Formats are `weechat`, `irssi`, `znc` and `znc-b`. Optional `--timezone HOURS` (default `0`), `--dst` and `--poll-ms N` (default `1000`, minimum `100`) match translator settings. The server reads complete lines appended to the source, parses them with the translator's parser, and atomically updates `listing.txt`, `actor_registry.bin`, `meta.json` and ban entries in `database.json`. It uses `MCA_REGISTRY_WORD_BYTES` when rewriting registries; use the same width as the existing archive.

`output/database.json` records how far each source file has been read in a `logfiles` object keyed by canonical absolute path. The translator records the file position after a successful import. `mca-web` resumes from that byte and saves its own committed position after appending new messages, so restarting the web server does not reimport lines it already handled. If the archive and logfile were moved together and the canonical path no longer matches, a single database entry with the same basename is used. With no saved entry, the watcher starts at the current end of the file and ignores existing lines. If the source is rotated, replaced by another inode, or is shorter than its saved position, it is read from byte zero; if a file is rewritten in place with the same size and path, byte tracking cannot detect that.

Only one writer should modify `output/` at a time. Do not run the translator into the output directory while `mca-web` is tailing it. Live writes invalidate a changed day's `.pages` sidecar, and starting live mode removes the snapshot `players.sqlite3` index; rebuild indexes after stopping updates. Messages are published before they enter the browser update buffer, so a failed append is retried from the last committed source byte rather than silently skipped.

The website's **Live updates** checkbox is off by default and appears disabled when the server was started without `--logfile`. Once a visitor enables it, the page polls new records every second for the current date or player view. With the default oldest-to-newest order, updates appear at the end after the page's existing messages are loaded; duplicate message IDs are skipped, and ban/unban events update the ban list. Other player sort orders reload the listing when new records arrive. Context, embed and filtered views do not append live messages. The threshold and external log format/parser remain unchanged when live updates are off.

## Registry compatibility and web settings

For `actor_registry.bin` generated by a 64-bit little-endian Linux translator and read on a 32-bit little-endian board, set `MCA_REGISTRY_WORD_BYTES=8` for both readers. Use `4` for registries written on 32-bit ARM. The default matches the reader's native `unsigned long`; use a consistent writer width for all days in one snapshot. This setting selects the width of existing registry fields, not byte-order conversion, and does not apply to much older per-player CLI files. The `.pages` format is always little-endian with fixed-width fields.

```sh
# In the directory containing output/ and web/ (binaries in PATH):
MCA_REGISTRY_WORD_BYTES=8 mca-search PlayerName seen
MCA_REGISTRY_WORD_BYTES=8 MCA_WEB_WORKERS=2 mca-web
```

The HTTP server defaults to two workers, IPv4 all interfaces, port 8888. For local testing set `MCA_BIND_ADDRESS=127.0.0.1` and optionally `MCA_PORT`. With slow storage, compare one and two workers under your own concurrent workload. Static assets stream from file descriptors.

With no global index, rare or missing players can still require scanning many daily registries. Existing archives with omissions from old translator rollover behavior cannot recover omitted rows from an index. Reimport from source logs into a separate directory if you need those records; reimporting can change byte-offset message IDs.
