# Living World — Modern Vehicle Pack (experimental)

59 candidate modern vehicles for original GTA SA model slots. **No DFF/TXD assets are distributed or installed by this repository.** This is a replacement workflow, not an extension of the model ID limit. Each model retains the original slot, traffic/mission behavior and handling unless separately modified. Model names are targets, not verified downloads.

## Build a local pack

1. Obtain licensed/authorized GTA SA classic PC replacement pairs expressly designed for the relevant original slot. Keep donor credits and licenses. Do not use GTA V/Definitive Edition assets directly. For example, put the correct `infernus.dff` and `infernus.txd` into `assets/411/`. Do not rename unrelated models blindly. No downloads or game file changes are performed by the script.
2. From the repository root, run `python tools/modern_vehicles/stage_modern_vehicles.py --vehicles-ide "C:/Games/GTA San Andreas/data/vehicles.ide" --assets assets` for a dry run. Add `--output staged_vehicles` to create a new folder. It checks slot names, paired RenderWare headers, shared texture dictionaries, duplicate targets, additional game files and hashes. Header validation is not full RenderWare validation.
3. Back up the entire game and saves. Import the staged DFF/TXD files into a COPY of the original `models/gta3.img` with a compatible IMG editor, rebuild the archive, and use it in a separate test installation. Alternatively use Mod Loader ONLY if compatible with the exact GTA Reversed build; compatibility is not verified. Do not import the JSON report into IMG. Test one vehicle at a time.
4. Check collision, wheel position, passengers/doors, driving and damage, traffic streaming, mission compatibility and garage/chauffeur actions. Tuning parts, handling changes, police, emergency, aircraft and special vehicles are out of scope for this initial pack. Even civilian slots may be used in scripted missions. Roll back on any issue.

Tests: `cd tools/modern_vehicles && python -m unittest -v`. Fixtures are synthetic header samples, not playable models. The actual pack and Windows/in-game tests require local game assets.

References: https://wiki.gtaconnected.com/wiki/Resources/GTASA/VehicleModels and https://www.gtainside.com/tutorials/how-to-install-gta-san-andreas_beginner-guide/ .

## Automatic IMG construction (V0.3 integration)

Instead of a manual IMG editor, build a **new** archive from your own copy of the classic PC game:

```powershell
python tools/modern_vehicles/build_vehicle_img.py --vehicles-ide "C:/Games/GTA SA/data/vehicles.ide" --assets assets --source-img "C:/Games/GTA SA/models/gta3.img" --output-img gta3-modern.img
```

The builder preserves original entry names and order, packs files contiguously on 2048-byte sectors, checks bounds and duplicate/overlapping entries, verifies replacement payloads, and refuses an existing output or the original archive as output. It does not install anything in the game folder. Back up your game; use the resulting archive named gta3.img only inside a separate test installation. No guarantee of streaming stability, tuning or physical compatibility until tested in the engine. Assets must be supplied by the user; no third-party game content is distributed.

Source format: https://www.grandtheftwiki.com/IMG_Archive (VER2); see also source/game_sa/Streaming.cpp, CStreaming::LoadCdDirectory.

Model discovery (verify actual slots, platform, instructions and rights before use): https://libertycity.net/files/gta-san-andreas/220195-bmw-m5-g90.html ; https://libertycity.net/files/gta-san-andreas/ ; https://www.gtainside.com/tutorials/how-to-install-gta-san-andreas_beginner-guide/ . These are leads, not verified or redistributed assets. The catalogue slot assignments may need revision to match author-approved replacements.
