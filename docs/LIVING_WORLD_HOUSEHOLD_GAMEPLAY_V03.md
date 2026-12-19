# Living World household gameplay V0.3 (experimental)

Stacked on PR #41. The branch contains real code, but this is not a tested playable release.

## What changed
- 84 catalog kinds (six append-only additions: prepared meal, pet food, detergent, repair kit, drinking water and remote control). Up to 256 simulated instances and 32 loaded object bindings as before.
- Atomic stock transfer between nearby registered containers. Cooking uses two units of ingredients, powered and closed oven/microwave or powered grill, creates one prepared meal, dirties appliance. Feeding, cleaning and repair consume supplies. This is abstract household inventory, not CJ's GTA inventory; earlier manual simulation actions remain available.
- Virtual pet intent prioritizes hunger, rest and play. Optional local routine uses observed game-clock minutes, skips large discontinuities, stops on mission/area/unsafe player transitions, no offline catch-up. Pet needs advance in the current area; automatic housekeeping uses one detergent unit for up to one job per hour. Toggles are session-only, off on load/reset.
- Virtual channel/mode 0–15 and volume 0–100 for TV, console, speakers, computer and projector. Settings only; no actual video/audio/game playback. Save schema version 2 extends item rows with channel and volume. Version 1 defaults to channel 0, volume 50. Invalid data follows existing recovery path. Not yet tested against real saves.
- Native glass: manually bind an exact model ID to a Window item, only ordinary visible collidable game object, not attached/mission/garage/pickup; engine must identify glass with two collision triangles referencing exactly four vertices. Within 2m, off mission, no wanted level, requests CGlass::WindowRespondsToCollision and records break only if engine flag confirms. No area-wide break, no arbitrary model destruction. Physical replacement of broken glass is not implemented; repair-kit action affects simulated state only.
- Native door: bind an Entry door to already configured, ordinary, unlocked hinged CObject (valid start angle, movement constrained, collision enabled); read actual hinge angle, optionally request small angular impulse from resting/closed position using existing game moving-list physics. No forced rotation, no collision bypass, no guarantee of swing/open completion, no physical lock or garage/gate animation. Virtual locked state can disable request. Observe actual angle separately.
- Cooking may request existing native ambient activity after successful virtual recipe; no bespoke cooking animation. No changes to guest count, native staff or convoy systems.
- Blender + DragonFF script for static props, with DFF/TXD/COL3 outer header checks; excludes dog/cat, pool, window/glass, entry/garage doors and gates pending special model setup. No installed game files written. 77 eligible static types if all 84 are generated.
- Separate Blender source rig generator for dog/cat, with five basic keyframed clips each (idle, walk in place, eat, play and rest pose). These are stylized block prototypes; skeletons, weights and animations are not verified in Blender or GTA. No GTA ped registration, compatible DFF/IFP, navmesh or visible autonomous pets.

## Try source generation and conversion
Run with a clean output directory:
```sh
python tools/household_assets/generate.py --output household-source
python -m unittest discover -s tools/household_assets -v
blender --background --python-exit-code 1 --python tools/household_assets/export_renderware.py -- --source household-source --output rw-draft --kind 0
blender --background --python-exit-code 1 --python tools/household_assets/pet_rig.py -- --output pet-rigs
```
Install a DragonFF release supporting DFF, TXD and COL first, enable it in Blender, and use a fresh unsaved background session. Script relies on registered exporter operators described in the upstream source: https://github.com/Parik27/DragonFF . Test one model first; omit --kind only after verified. The script checks outer headers only, not materials, collision surfaces, pivots, geometry validity, GTA loader behavior or texture resolution. COL output uses copied simplified mesh geometry, not a bespoke collision model. Do not copy drafts to a live game. Pet script outputs .blend files, not IFP. Blender was not available locally to run either script.

## Gameplay test procedure (after Windows build)
Use a separate test installation and backups. Open existing House Party debug window, register items at marked stations and check IDs. Use Linked household activities for stock transactions, powered closed appliance recipes, feeding and cleaning. Enable local routine switches. Use TV power then mode/volume. Confirm virtual values persist through reload. For a known compatible native window or hinged door only, bind exact model near CJ, follow experimental controls, confirm visible response and engine flags. Use only a test copy. Test save/load, leaving house/interior, missions, streaming, collisions, unrelated objects and 12–24 guests.

## Validation status
Portable state tests extended for stock conservation, cooking preconditions, supply consumption, pet intent, media, area and clock rollover. Python source generator test count updated. Tests have not been executed in this session. Full MSVC build, DragonFF exports, model survey, render/animation integration and in-game acceptance remain pending. Keep draft. No master change. Remaining: physical glass replacement, complete animated door/drawer/gate/garage control, real media and cooking, pet rig export/IFP and AI actor runtime, exact house placement/collision/streaming, native staff/security/utilities and inventory integration. This is not a claim that all requested features are complete.
