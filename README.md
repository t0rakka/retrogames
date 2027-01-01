# Retro Games

Git holds the game code, shared [engine](engine/), build files and tools.
A separate directory on a mounted share holds the game data. Each checkout
has a local working copy of the assets, so builds and play work offline.

## Workstation setup

Clone the source repository and run these commands from its root. The data
tool needs only Python 3.9 or newer. On Windows use `py -3` in place of
`python3` and a path such as `"\\nas\games\retrogames-data"`.

```sh
python3 tools/data.py config /mnt/nas/retrogames-data
python3 tools/data.py pull
python3 tools/data.py verify
```

The first command remembers an absolute path in the ignored file
`.tools-data`. Alternatively set `RETROGAMES_DATA` once in your environment.
The command-line override `--store PATH` before the command takes precedence
over the environment, which takes precedence over the saved path.

Without NAS access, obtain a data ZIP and run the following command instead.
The tool checks all entries against the embedded SHA-256 index before writing.
Use an archive from a trusted source.

```sh
python3 tools/data.py restore ../retrogames-data.zip
```

## Building games

Each game has its own build instructions and build directory.

| Game | Builds |
| --- | --- |
| [Borrowed Time](games/borrowed-time/) | Offline HTML and browser |
| [Commando](games/commando/) | Native Vulkan and [WebGPU](games/commando/web/) |
| [The Dallas Quest](games/dallas-quest/) | Offline HTML and browser |
| [Mindshadow](games/mindshadow/) | Offline HTML and browser |
| [Neuromancer](games/neuromancer/) | Native Vulkan and JavaScript preview |

The game builds have their own dependencies. Keep shared CMake files under
`cmake/` and the engine under `engine/`. Each game reads `games/<name>/data/`.
Commando's production inputs live under `data/inputs/` and are excluded from
the runtime HBS. Local publishing uses the ignored `arcade/` tree separately.
Data commands never publish anything.

## Editing assets

Pull before starting work. Push uploads new and modified files, and pull
refreshes local files from the store. A matching name is overwritten in the
chosen direction. Neither command deletes destination-only files. Verify
reports missing, changed and extra files and exits nonzero on differences.
Use `--game NAME` to limit any transfer, comparison or archive to one game.

```sh
python3 tools/data.py verify --game commando
python3 tools/data.py push --game commando --dry-run
python3 tools/data.py push --game commando
python3 tools/data.py verify --game commando
```

Each replacement is written to a sibling temporary file, flushed, re-read
and checked against SHA-256 before atomic replacement. A push saves the
last replaced copy of each file under `.previous/` on the share. Unchanged
files keep their previous copy. Review differences before pushing from another
machine. The last writer wins and there is no automatic conflict merge.

* To discard local edits, run `python3 tools/data.py pull --game commando`.
* To recover after a bad push, preview `python3 tools/data.py pull --previous --game commando --dry-run`.
  Omit `--dry-run` to copy those previous files locally. This restores all
  available prior copies for that game, potentially from different pushes.
  Review the result before pushing it back. A first upload has no predecessor.

## Store maintenance

For a new store, create a separate directory outside the checkout, configure
its path, then run `python3 tools/data.py init` once. It indexes any existing
`games/<name>/data/` files. Populate an empty store by pushing from a complete
checkout. To relocate a store, copy the whole folder including hidden entries
and `SHA256.json` while idle. Configure the new path and verify it.

```sh
python3 tools/data.py archive ../retrogames-data.zip
python3 tools/test_data.py
```

The portable ZIP contains the current data and checksum index. It excludes
history, private settings and Arcade. Choose a new filename for each export.
Only distribute assets you have permission to share.

A writer reserves `.data-lock/`. If a machine crashes, first confirm that
no writer is active, then remove the abandoned empty lock directory. If
`.pending.json` exists, run `python3 tools/data.py recover` to check the
interrupted push against both known sets of checksums. Re-run the push
to complete it. Unexpected changes stop recovery. Keep independent NAS
backups for failures or corruption. The one prior copy is per file.
