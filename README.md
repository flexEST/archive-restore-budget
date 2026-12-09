# Archive Restore Budget

Decide whether a snapshot restore will fit a staging disk **before** reserving capacity. Replay a snapshot chain to find the files that would be restored, deduplicate identical staging objects, and check whether all required objects can be recovered. A duplicate can satisfy a missing copy only when the digest is present in the selected ancestry, not merely on an unrelated branch.

## Try it

```sh
g++ -std=c++17 -O2 -Wall -Wextra -Werror -pedantic budget.cpp -o /tmp/archive-restore-budget
/tmp/archive-restore-budget examples/chain.tsv target 1500 5
/tmp/archive-restore-budget examples/chain.tsv complete 1500 5
/tmp/archive-restore-budget examples/chain.tsv complete 1359 4
sh tests/run.sh
```

The first run is within capacity but reports `media/shot.jpg` missing. The second fits: three restored files add up to 740 bytes, with two unique staged blobs at 620 bytes, for 1,360 bytes and five file inodes at peak. The third exceeds both limits. All data is synthetic.

## Manifest format

UTF-8 TSV with no header; blank lines and lines beginning with `#` are ignored. The file is a list of snapshots in parent-before-child order, each followed by its local changes.

| Record | Columns after type |
|---|---|
| `S` | Snapshot ID, parent ID or `-` for a root |
| `F` | Relative file path, 64-character lowercase SHA-256, uncompressed size in bytes, `ready` or `missing` |
| `D` | Relative path of an inherited file to remove |

IDs allow ASCII letters, numbers, underscores, and hyphens. File path components also allow dots; empty components, absolute paths, and `.` and `..` components are rejected. One edit per path per snapshot. A known blob remains available even if a later path is deleted or overwritten. Digest and size are declarations; the CLI does not scan backup contents or certify integrity.

Run `budget MANIFEST TARGET MAX_BYTES MAX_FILES`. Limits are inclusive. Standard output is tab-separated with missing paths sorted. Exit **0**: complete and within capacity. Exit **1**: missing objects and/or over budget. Exit **2**: invalid input or arithmetic overflow.

Peak means **all unique staged payloads plus all independently materialized final files**. Estimates are logical content bytes and regular-file inodes, not block allocations: allow headroom for filesystem metadata and directories. Does not connect to any service, read archive contents, or restore files. MIT license.
