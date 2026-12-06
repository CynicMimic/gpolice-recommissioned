# Original-file preservation for native saves

The native game deleted `GPOLICE.CFG` from the private asset view because the
original `DeleteFileA` implementation resolved a read path and then unlinked it.
The view entry was a symlink; the source payload remained present. Rename,
directory removal, `OpenFile(OF_DELETE)`, readonly attribute changes and one
truncate-open case had the same potential to bypass the save overlay.

`patches/pcrecomp-overlay-mutations.patch` is a delta against the already applied
native/runtime patches. It changes only `hle_path.c`, `kernel32_ext.c` and four
helper declarations in `win32hle.h`. The complete portable patch stack has been
replayed from the pinned upstream revision and matches these working files.

## Implemented behavior

- File reads still merge the original asset tree with the private save tree,
  matching names without case. All writes under an active overlay resolve to a
  private path. Writes outside that union are rejected.
- Delete operations create persistent, case-insensitive markers under
  `saves/.hle-overlay/deleted/<logical path>/.deleted`. They remove a private
  copy when present and leave the original entry and its payload intact. Markers
  for directories also hide original descendants. A new private object overrides
  its marker, permitting delete/recreate and empty-directory recreation.
- Direct reads, legacy opens, attribute lookup and directory enumeration honor
  those markers. The metadata directory is reserved and never enumerated to the
  guest. Relative operations from a newly created private working directory map
  back to the same logical union path.
- File moves publish a complete private copy without replacing an existing
  destination, then hide the source. Copy errors leave no published partial
  destination; a failure to hide the source removes the new destination again.
  Both original-backed and private files use this path. Readonly files can be
  renamed while retaining their readonly attribute.
- Empty-directory moves and merged-empty directory removal are supported.
  Nonempty directory moves return failure explicitly. A missing destination
  parent is an error; existing original parents can be materialized privately.
- Readonly attribute changes copy original files before changing their mode.
  Readonly file writes/deletes are rejected; directories ignore that Win32 bit.
  `TRUNCATE_EXISTING` requires write access and truncates a private copy.
  `SetFileTime` cannot change a base file through a read-only host handle.
- Existing private symlinks, symlink ancestors and shared hard-linked files are
  rejected before mutation. This covers accidental aliases back into preserved
  inputs. Read access to the asset view's original symlinks is retained.
- Successful creates/truncates invalidate the path cache even when the original
  logical file already existed. Otherwise a new private copy could be written
  successfully while subsequent reads incorrectly returned the original.

The metadata is intentionally retained between runs. Removing the entire private
save tree resets these virtual deletions; the original tree does not need repair.
Do not remove individual markers as routine cleanup because they encode the
visible saved filesystem state.

## Validation

`tests/save_overlay.c` is a synthetic guest test using a unique temporary fixture.
It does not start the game and does not touch its source assets. It exercises:

- A base `GPOLICE.CFG` symlink: delete, exact/wildcard absence, overlay reset,
  private recreation, repeated deletion and rename.
- Plain base file replacement/readback, base and private rename, destination
  collision, missing source/parent, readonly rename, private attributes and
  truncation access checks.
- `OpenFile(OF_DELETE)`, merged directory enumeration/removal/recreation,
  private-only directories and operations relative to their working directory.
- Persistent ancestor markers, empty-directory rename, nonempty move rejection,
  source-marker failure with destination rollback, symlink/hardlink mutation
  rejection, outside-root writes and overlong guest names.
- Unchanged bytes, device/inode, mode/type, size and nanosecond modification time
  for ten original fixture file entries and four original directories. Access
  times are excluded because asset reads may update them.

The final standalone test passes; its log and source hashes are in
`evidence/overlay-mutations.log` and `evidence/overlay-mutations.json`.
`evidence/overlay-patch-verification.json` records the clean patch replay.
The parent task also integrates this test as CTest `original-file-preservation`.
Actual asset hashes and private native launch results are recorded separately by
that task; synthetic fixture checks do not establish gameplay or audio behavior.

## Explicit limits

This is a trusted local save overlay, not a sandbox against hostile concurrent
host filesystem changes. It does not implement nonempty directory moves,
Windows file-sharing/delete-pending semantics, arbitrary attribute flags, or
complete `FILE_WRITE_ATTRIBUTES` handle access. CopyFileA retains pre-existing
completeness limits such as same-file handling and some I/O error reporting;
its destination is nevertheless confined to the private tree. Crash-consistent
multi-file transactions and full Windows filesystem behavior remain outside this
bounded correction.
