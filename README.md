# Keeper Nexus

Keeper Nexus is a playable dungeon-management development build based on
[KeeperFX](https://github.com/dkfans/keeperfx). It adds an OpenGL world renderer
with animated 3D creatures, creature-specific lairs, redesigned room scenery,
and a refreshed interface. The Arena has a recessed training floor reached by
stairs. The Sandbox lets you build rooms and inspect the creature roster.

![Keeper Nexus Sandbox showing lairs, the Beast Den, treasury gold, creatures and the Units sidebar](docs/screenshots/dungeon-overview.png)

[View the screenshot gallery](docs/screenshots.md)

The screenshots show a local installation with optional art and creature packs
enabled. Start from a full KeeperFX installation with the required Dungeon Keeper
data, then apply a Keeper Nexus build. Local graphics packs and third-party
Workshop assets can be added to that installation according to their licences.

## Avatar and room performances

The Avatar uses the Guardian model on the battlefield. A claimed lair shows the oak bed, with fitted bedding and a breathing animation when the Avatar sleeps. A regular torture station plays the six-second Submission Frame performance. The frame and character follow the same simulation clock, including when the game is paused. These assets are included in `config/fxdata/models`.

Build the engine with the [KeeperFX and Rust build instructions](docs/keeperfx-rust.md). The native models use the [Keeper Nexus creature format](docs/creature-models.md). The public sleeping mesh uses an original low-detail face. The scene exporter supports the locally supplied body overlay with `--local-body`.

## KeeperFX upstream

[KeeperFX website](https://keeperfx.net) · [Keeper Klan community](https://discord.gg/hE4p7vy2Hb)


### About KeeperFX

KeeperFX (Dungeon Keeper Fan eXpansion) is an open-source project that aims to fix up, enhance and modernize 
the classic dungeon management game, [Dungeon Keeper](https://en.wikipedia.org/wiki/Dungeon_Keeper).
This project is dedicated to providing an improved and customizable gaming experience while staying true to the spirit of the original game.

KeeperFX is a standalone game but requires a copy of the original game files as proof of ownership.
These files can be automatically copied from your old CDs, or from a digital edition like the ones from EA or GOG.

Originally, KeeperFX started out as a decompilation project, where we took the original game executables and reversed them back into usable code. 
Currently the whole codebase of Dungeon Keeper is remade and all code has been rewritten.


### Upstream features

- Windows 7/10/11 and Linux support
- Higher screen resolutions
- Increased FPS, decoupled gfx and game logic
- Improved and modernized controls
- Many bugfixes
- Map, campaign and modding customizability
- Improved AI
- Modern multiplayer protocol
- Additional campaigns, maps, creatures and other content
- ...


## How to play

Installation instructions and a FAQ can be found on the [Github Wiki](https://github.com/dkfans/keeperfx/wiki).

On Linux, see [KeeperFX on Linux](docs/linux.md).

Keeper Nexus can use local KeeperFX Enhanced artwork for menus, campaign landviews, the parchment map,
loading and splash screens, the torture chamber, interface sprites, and cinematics.
Generate the optional pack with Python, Pillow, NumPy, and the Enhanced project's `dernc` tool.

```sh
python tools/import_enhanced_ui.py "../KeeperFX - Enhanced" out/stock-run config/fxdata/nexus-hd-ui.zip
cp config/fxdata/nexus-hd-ui.zip out/stock-run/fxdata/
cp -a config/fxdata/nexus-hd-movies out/stock-run/fxdata/
```

Both renderers load the pack from `fxdata`. The game uses the original assets for missing or
mismatched entries. HD campaign art covers the original Dungeon Keeper campaign.

To use a local `dungeonkeeperii.zip` font archive, run the importer with Pillow and fontTools installed.
The generated font pack belongs in the game's `fxdata` directory. The original fonts supply fallback glyphs.

```sh
python tools/import_dungeonkeeperii_font.py ~/Downloads/dungeonkeeperii.zip out/stock-run/fxdata/nexus-font.zip
```

The OpenGL renderer can load lossless RGBA8 KTX2 companions for the 512-pixel terrain and model textures.
Generate them beside the original PNGs with Python and Pillow.

```sh
python tools/convert_world_textures_ktx2.py out/stock-run
```

Companions store raw RGBA8 pixels and can be larger than the PNGs. The game uses the PNG when a
companion is unavailable, invalid, or older than the PNG. Rerun the converter after editing source art.

You will need the original Dungeon Keeper files, either from an old CD or from the digital edition available on
[EA](https://www.ea.com/games/dungeon-keeper/dungeon-keeper),
[GOG](https://www.gog.com/game/dungeon_keeper)
or [Steam](https://store.steampowered.com/app/1996630/Dungeon_Keeper_Gold/).


## Development
To get started with KeeperFX development, refer to the [Development Guide](https://github.com/dkfans/keeperfx/wiki/Building-KeeperFX) for 
detailed instructions on setting up a development environment and building KeeperFX from source.
For a native Linux build, see [Building from source](docs/linux.md#building-from-source).

Keeper Nexus builds its model parser and render frame handoff with `rustc` (Rust 1.74 or newer).
For a 32-bit Windows build that targets Windows 7, install the Rust 1.77.2 MinGW target and select it before building.

```sh
rustup toolchain install 1.77.2 --profile minimal --target i686-pc-windows-gnu
RUSTUP_TOOLCHAIN=1.77.2 ./build-cmake.sh
```

Run the Rust tests with `rustc --edition=2021 --test src/kfx/rust/lib.rs -o out/rust-tests` and `out/rust-tests`.

If you wish to discuss development, you can join the [Keeper Klan discord](https://discord.gg/hE4p7vy2Hb) and ask to 
be added to the KeeperFX development channel.


## Components
| Component | Language | Info |
|---|---|---|
| [KeeperFX](https://github.com/dkfans/keeperfx) | C, C++ | - |
| [Launcher](https://github.com/dkfans/keeperfx-launcherwx) | C++ | Official Launcher to edit settings and start the game with run options. |
| [FXGraphics](https://github.com/dkfans/FXGraphics) | - | Sources of KeeperFX graphics files. |
| [FXSounds](https://github.com/dkfans/FXsounds) | - | Sources of KeeperFX audio files. |
| [Masterserver](https://github.com/dkfans/keeperfx-masterserver) | PHP (CLI) | Multiplayer masterserver. Allows players to easily find public lobbies of others. |
| [Website](https://github.com/dkfans/keeperfx-website) | PHP | https://keeperfx.net |


## Tools
| Tool | Usage |
|---|---|
| sndbanker | Makes usable ingame sounds from SFX archives. |
| po2ngdat | Converts `.po` files (language) to `.dat`. |
| png2bestpal | Decides the best in-game color palette for an image and creates a `.pal` file. |
| png2ico | Converts `.png` files to `.ico`. |
| pngpal2raw | Creates a `.raw` image file that can be used by the game from a `.png` and a `.pal` (palette) file. The palette file can be created with _png2bestpal_. |
| rnctools | Handles the RNC compression of many original DK data files. |
| dkillconv | An unfinished tool to convert a map to a text based format. |


## Further Improvements
KeeperFX could be further improved in these key areas:
- Multiplayer performance and features
- Expand and improve AI / Computer player behavior
- Improve pathfinding performance
- Expand creative freedom for modders even further
- Native cross-platform support
- Improve code readability and maintainability
- Lua support
- ...


## Contributing

Open a [Keeper Nexus issue](https://github.com/TamsynnImogen/KeeperNexus/issues)
or submit a pull request for changes to this project. Report upstream issues in
[KeeperFX](https://github.com/dkfans/keeperfx/issues) when they reproduce there.


## Upstream code signing

KeeperFX uses free code signing from [SignPath.io](https://about.signpath.io/)
and a certificate from the [SignPath Foundation](https://signpath.org/).


## License
This project is licensed under the [GNU General Public License v2.0](LICENSE).
Feel free to use, modify, and distribute it according to the terms of this license.

### Keeper Nexus MCP Assist

In a single-player dungeon, right-click **Assist** and turn **MCP Assist** on. Configure an MCP client to launch the stdio command `python3 /path/to/KeeperNexus/tools/keeper_nexus_mcp.py`. It connects to localhost on port 5599 by default. Use `--port` to match a different `API_PORT` from `keeperfx.cfg`.

The client can read keeper status, inspect explored terrain, and mark or clear worker dig orders. Toggle **MCP Assist** off to disconnect it.

### Starting ritual knowledge in maps

Temple workers discover rituals while they have no preparation work. A map can start a keeper with a known ritual by putting `RITUAL_AVAILABLE(PLAYER0,FORTIFY,1)` in its level script, or by calling `PLAYER0:set_ritual_available("FORTIFY", true)` in Lua.
