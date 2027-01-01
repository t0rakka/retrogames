# Retro Games

Git stores the game code, shared [engine](engine/), build files and tools.
**Zippy** manages the large files in `games/<game>/data/`. Each checkout
has a local copy, so you can build and play offline after the first download.

[Install Zippy](#workstation-setup) · [Get game data](#get-game-data) ·
[Build a game](#building-games) · [Edit assets](#editing-assets) ·
[Share an HBS package](#sharing-selected-edits) · [Recover files](#history-and-pruning)

## Workstation setup

Clone this repository and open a terminal in its root directory, where
`zippy`, `zippy.cmd` and `tools/data.py` live. Choose your platform below.

* **Python 3.9 or newer** is enough for normal work with a mounted NAS.
  Zippy uses the standard library. There is no pip install step.
* **HBS packages** require Mango's command-line tools. Install them if you
  receive assets as a file or want to send a package to someone else.
* You can use the launcher in the checkout directly or install it on your
  user PATH to run `zippy` from any directory inside a trusted checkout.
  The launcher finds the current checkout's `tools/data.py`.

### Linux

Install Python 3 with your distribution's package manager if needed
(`sudo apt install python3` on Debian or Ubuntu, `sudo pacman -S python` on Arch).
Check Python and run the local launcher.

```sh
python3 --version
./zippy --help
```

To install the command for your user account, run these commands from the
repository root.

```sh
mkdir -p "$HOME/.local/bin"
install -m 755 zippy "$HOME/.local/bin/zippy"
export PATH="$HOME/.local/bin:$PATH"
zippy --help
```

If the directory is missing from PATH in new terminals, put the `export`
line in `~/.bashrc` for Bash or `~/.zshrc` for Zsh.

### Windows

Install [Python 3 for Windows](https://www.python.org/downloads/windows/).
Open PowerShell in the repository root and check the launcher.

```powershell
py -3 --version
.\zippy.cmd --help
```

If `py` is unavailable, check `python --version` instead. The wrapper tries
`py -3` first and falls back to `python`. In Command Prompt you can run
`zippy.cmd --help` directly.

To install the command for your account, copy **both** launcher files to
the same directory. The following PowerShell commands add it to the current
session and your user PATH.

```powershell
$bin = Join-Path $env:LOCALAPPDATA 'Programs\Zippy'
New-Item -ItemType Directory -Force -Path $bin | Out-Null
Copy-Item -Path .\zippy, .\zippy.cmd -Destination $bin
$userPath = [Environment]::GetEnvironmentVariable('Path', 'User')
if (($userPath -split ';') -notcontains $bin) {
    [Environment]::SetEnvironmentVariable('Path', "$bin;$userPath", 'User')
}
$env:Path = "$bin;$env:Path"
zippy --help
```

### macOS

Install [Python 3 for macOS](https://www.python.org/downloads/macos/) or
use `brew install python` if you use Homebrew. From the repository root,
check Python and try the launcher.

```sh
python3 --version
./zippy --help
```

To install the command for your user account, run the following in Terminal.

```sh
mkdir -p "$HOME/.local/bin"
install -m 755 zippy "$HOME/.local/bin/zippy"
export PATH="$HOME/.local/bin:$PATH"
zippy --help
```

For Zsh, put the `export` line in `~/.zshrc` to keep it across sessions.

### Mango tools for HBS

Follow the Mango build and install guide for
[Linux](https://github.com/t0rakka/mango/blob/main/docs/installation/setup-linux.md),
[Windows](https://github.com/t0rakka/mango/blob/main/docs/installation/setup-windows.md)
or [macOS](https://github.com/t0rakka/mango/blob/main/docs/installation/setup-macos.md).
Build Mango as a top-level project with `MANGO_BUILD_TOOLS=ON` and
`MANGO_INSTALL=ON`. Add the installation's `bin` directory to PATH.
Check that the terminal you use for Zippy can find both tools.

| Platform | Check the installation |
| --- | --- |
| Linux and macOS | `command -v mango-compress mango-decompress` |
| Windows PowerShell | `Get-Command mango-compress, mango-decompress` |

## Get game data

Use **one** of the following setup paths. The examples below use the
installed command. If you skipped the PATH step, substitute `./zippy` on
Linux or macOS and `.\zippy.cmd` in Windows PowerShell. Run the examples
from the repository root.

### From an existing NAS

Mount the share first. Zippy calls the shared data folder the **origin**.
Choose the command for your machine and replace the example path with the
folder containing `.zippy/` and `games/`. The origin must be outside the
checkout. It can also be a local directory.

| Platform | Configure once per checkout |
| --- | --- |
| Linux | `zippy config /mnt/nas/retrogames-data` |
| Windows | `zippy config "\\nas\games\retrogames-data"` or `zippy config "Z:\retrogames-data"` |
| macOS | `zippy config "/Volumes/Games/retrogames-data"` |

Download the files and compare their SHA-256 checksums with the origin.

```sh
zippy pull
zippy verify
```

For just one game, run `zippy pull --game commando` followed by
`zippy verify --game commando`. A new checkout must pull the game or the
whole store before pushing to an existing origin. Run `init` only when
[creating a store](#archive-and-maintenance).

The origin is saved in the editable local file `.zippy/config`.

```ini
[remote]
origin = /mnt/nas/retrogames-data
```

Use an absolute path in this file. For a one-off override use
`zippy --store /path/to/retrogames-data verify`. The command-line path
takes precedence over the `RETROGAMES_DATA` environment variable, which
takes precedence over the config file. Git ignores `.zippy/` and each
game's `data/` directory.

### From an offline HBS package

Put the supplied package next to the repository directory. Adjust the path
if you stored it elsewhere. No NAS configuration is needed.

```sh
zippy restore ../retrogames-data.hbs --dry-run
zippy restore ../retrogames-data.hbs
```

Restore checks the package against its embedded manifest and writes files
to their original paths. **Matching local files can be overwritten.** Back
up any edits before restoring. To send changes back without NAS access,
[export the edited files](#sharing-selected-edits).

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

Pull before working. Edit files in the local data directory, then stage
your changes with `add`. You can give it a file, a wildcard or a directory
to include recursively. Only staged changes go to the origin.

For example, start with `zippy pull --game commando`. After editing the
artwork, review and upload just that game's changes.

```sh
zippy add games/commando/data/art/
zippy status --game commando
zippy push --game commando --dry-run
zippy push --game commando
```

`add` records SHA-256 checksums. If you edit a staged file again, add it
again. A missing file by itself never stages a removal. For an intentional
deletion, review the staged path before pushing.

```sh
zippy rm games/commando/data/bad_image.jpg
zippy status --game commando
zippy push --game commando --dry-run
```

Confirm with `zippy push --game commando` or cancel with
`zippy unstage games/commando/data/bad_image.jpg` before pushing.
The file stays on disk until push. A successful deletion moves the matching
working copy to local `.zippy/trash/`. Other clients do the same on pull for
previously tracked, unchanged copies. Untracked files stay local.

Use `--game commando` on status, push, pull, verify, archive or restore to
limit the operation to one game. Status is offline. Verify reads the actual
share and working files and reports missing, modified and extra files.

### When two workstations edit the same file

Zippy rejects stale changes to the same path and checks all staged paths
before uploading. If another client changed a file, save your edits outside
the data tree, unstage the path and pull the new copy. Compare the two
binaries and stage your chosen version. Use `pull --force` only to discard
unstaged local edits. Changing the origin to a different store also requires
an explicit full pull with `--force`. There is no force push.

## History and pruning

The share contains the current `games/<game>/data/` trees, a SHA-256 catalog
at `.zippy/index.json` and previous bytes under `.zippy/objects/`. Files
with identical old contents share one stored object. Each path has its own
revision list. A deletion keeps the last live version recoverable.

To inspect an older asset, pick **one** of these commands. Start with a
clean working copy.

```sh
zippy pull --previous games/commando/data/art/title.jpg
```

For two revisions back, use `zippy pull --back 2 games/commando/data/art/title.jpg`.

Historical pulls only change the working copy. To make the restored file
current on the NAS, review it, run `zippy add games/commando/data/art/title.jpg`
and then `zippy push --game commando`.
Without a path, historical pulls act on every matching file with enough
history. Pruning applies to the whole store, including deleted paths.

| Command | Retention |
| --- | --- |
| `zippy optimize` | Current files and the most recent prior version per path |
| `zippy optimize-harder` | Current files only. Deleted files become unrecoverable through Zippy. |

Preview either with `--dry-run`. Pruning asks for confirmation unless given
`--yes`. Keep independent NAS backups. Anyone with direct write access to
the share can bypass the tool, so use NAS permissions to control access.

## Sharing selected edits

| Command | Reads from | Writes to |
| --- | --- | --- |
| `export` | Selected local files | New HBS package |
| `import` | HBS package | Local data and staging area |
| `archive` | Current origin files | New HBS package |
| `restore` | HBS package | Local data only |

Export directly from the working tree without staging or connecting to the
NAS. The last argument is the output filename. Pick a directory recursively,
a wildcard or several individual files.

```sh
zippy export games/dallas-quest/data/ ../dallas.hbs
zippy export games/commando/data/art/*.png ../artwork.hbs
```

HBS packages use Zstandard level 1. Each contains the selected assets at
their repository-relative paths and one root `index.zippy` manifest listing
file sizes and SHA-256 checksums. No manifest goes into a game's data tree.

On the receiving checkout, pull the latest origin data before importing.
Use packages from a trusted source. Import extracts into scratch space and
checks the entire package before installing and staging changed files.

```sh
zippy import ../dallas.hbs --dry-run
zippy import ../dallas.hbs
zippy status
zippy push --game dallas-quest
```

Review all staged changes for the game before pushing. Import never pushes
or deletes files omitted from the package. Conflicting staged paths must be
unstaged first. Use `--force` only if you mean to replace unstaged local edits.
Use `--game NAME` to take one game from a multi-game package. Packages carry
no origin history, so review contributions even when the local copy is clean.

## Archive and maintenance

```sh
zippy archive ../retrogames-data.hbs
zippy restore ../retrogames-data.hbs --dry-run
zippy restore ../retrogames-data.hbs
```

Zippy uses HBS for all packages. Archive reads current files from the
origin and includes the `index.zippy` manifest. It excludes history, Arcade
and local settings. Choose a new filename for each export. Restore verifies all
entries before replacing matching local files. It works offline and leaves
the origin and staging state alone. Use trusted archives and distribute only
assets you have permission to share.

### Create or move a store

For the first setup, create an empty directory outside your checkout.
From a checkout with the assets already present and no previous origin,
initialize the store once. This example seeds one game.

```sh
zippy config /mnt/nas/retrogames-data
zippy init
zippy add games/commando/data/
zippy push --game commando --dry-run
zippy push --game commando
zippy verify --game commando
```

To move a store, copy the entire directory including `.zippy/` while idle.
Update the configured path and verify it.

### Interrupted transfers

Every replacement uses a verified sibling temporary file and an atomic
rename. A batch can be interrupted between files. If a process crashes,
first confirm no writer is running before removing any abandoned empty
`.zippy/lock/` directory on that client or share. If the share contains
`.zippy/pending.json`, run `zippy recover` to reconcile completed operations
against the old and planned checksums. Retry push from the original client
to finish. Unexpected bytes stop recovery.


### Troubleshooting

| Symptom | Check |
| --- | --- |
| Shell cannot find `zippy` | Try the checkout launcher from the repository root. Check PATH in the current terminal. |
| Launcher cannot find the checkout | Run from a directory under the repository root. Check that `zippy` and `tools/data.py` are both present. |
| Missing origin index | Check the mount and `.zippy/config`. The configured directory should contain `.zippy/index.json`. |
| Missing Mango tools | Check the [Mango installation](#mango-tools-for-hbs) in the same terminal. |
| Files appear untracked after restore | Restore works offline. Run `zippy pull` against the matching origin to establish the synchronized state. |

Run `zippy --help` or `zippy pull --help` for command options. To run
the storage tests with disposable data, use `python3 tools/test_data.py`
on Linux or macOS and `py -3 tools/test_data.py` on Windows.
