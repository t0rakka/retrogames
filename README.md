# Retro Games

Git stores the games, shared [engine](engine/) and build files. Large assets
live in each game's ignored `data/` folder.

## Requirements

Install **Mango** and **Zippy** once per workstation.

1. Build and install [Mango](https://github.com/t0rakka/mango) with
   `MANGO_BUILD_TOOLS=ON` and `MANGO_INSTALL=ON`. Native games use the Mango
   libraries. Add Mango's `bin` directory to PATH so HBS packages can use
   `mango-compress` and `mango-decompress`.
2. Install **Zippy 0.3.0 or newer** with Python 3.9 or newer to fetch and manage game assets.
   With sibling checkouts, run the command below from the Retro Games root.
   Open a new terminal before checking PATH.

| Platform | Install Zippy | Check PATH |
| --- | --- | --- |
| Linux or macOS | `python3 ../zippy/install.py` | `command -v zippy mango-compress mango-decompress` |
| Windows PowerShell | `py -3 ..\zippy\install.py` | `Get-Command zippy, mango-compress, mango-decompress` |

## Get game data

From this checkout, configure the mounted origin once and fetch the files.

```sh
zippy config /mnt/zippy/retrogames-data
zippy pull
zippy verify
```

Substitute your mount path or Windows UNC path. For a single game use
`zippy pull --game dallas-quest`. For offline setup with an HBS package,
use `zippy restore ../retrogames-data.hbs` instead. See the Zippy README
for Mango tool requirements, staging, backup and recovery.
Existing checkouts keep their local `.zippy/` settings. Pull learns the
registered folders from the NAS. To register a new game's assets, run
`zippy add games/<name>/data/` from the repository root, review
`zippy status`, then run `zippy push --game <name>`. Only staged files
are uploaded. Removing the registered directory with `zippy rm` retires
all its tracked files on the next push.

## Building games

Each game has its own build instructions and build directory.

| Game | Builds |
| --- | --- |
| [Borrowed Time](games/borrowed-time/) | Offline HTML and browser |
| [Commando](games/commando/) | Native Vulkan and [WebGPU](games/commando/web/) |
| [The Dallas Quest](games/dallas-quest/) | Offline HTML and browser |
| [Kammottava RÖYHTÄISIJÄ!](games/kammottava-royhtaisija/) | Offline HTML adventure in Finnish and English |
| [Mindshadow](games/mindshadow/) | Offline HTML and browser |
| [Neuromancer](games/neuromancer/) | Native Vulkan and JavaScript preview |
| [Riddle](games/riddle/) | Offline HTML adventure |

The game builds have their own dependencies. Keep shared CMake files under
`cmake/` and the engine under `engine/`. Each game reads `games/<name>/data/`.
Commando's production inputs live under `data/inputs/` and are excluded from
the runtime HBS. Local publishing uses the ignored `arcade/` tree separately.
Data commands never publish anything.
