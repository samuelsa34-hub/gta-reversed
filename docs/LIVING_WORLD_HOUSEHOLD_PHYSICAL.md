# Living World — household physical foundations V0.2

Stacked on household interactions PR #36. This is a prototype source-asset pipeline and native binding layer, not a fully playable furnished mansion.

## Generate and inspect
From the repository root with Python 3.10+:
```sh
python -m unittest discover -s tools/household_assets -v
python tools/household_assets/generate.py --output household-source
python tools/household_assets/placement.py --plan tools/household_assets/example_plan.json --output household-preview
```
Output directories must not exist. 78 original procedural OBJ meshes, a shared MTL, ten 8x8 solid-color PNG swatches and an indexed JSON manifest with metre-scale AABB bounds. Some types share generic enclosure geometry; pets are static block-model placeholders, not animal rigs. No proprietary GTA textures or geometry are copied. The project owner has not explicitly specified a separate redistribution license. The preview plan has illustrative offsets at world origin, NOT the existing mansion's surveyed coordinates. Do not install it in-game.

GitHub Actions runs tests and uploads the source archive when successful. Import OBJ in Blender, adjust geometry, pivots, UVs and scale, author real collision meshes and use a compatible RenderWare exporter (e.g. DragonFF: https://github.com/Parik27/DragonFF). No exporter is vendored; DFF/TXD/COL/IFP output is not generated here. Texture PNGs are sources, not TXD files. Character rigs, animations, translucent material setup and breakable glass collision are not present.

## Mapping and placement
Survey the actual reachable mansion in a disposable copy of the game; record the global origin, heading, area and station IDs. Set local offsets and yaw per object in a copy of the JSON plan. Review the placement output and model envelope against geometry; coincident origins are rejected but collisions, wall intersections, stairs and walkability are not checked. Area 0 is not a default for all interiors.

Optional export:
```sh
python tools/household_assets/placement.py --plan my_plan.json --mapping my_models.json --used-ids used_ids.json --output map_review
```
Mapping keys are stable catalog kind IDs (strings), e.g. {"0":{"model_id":19000,"model":"hh000","txd":"hh000","draw_distance":60}}. This number is an example, NOT a reserved or verified free slot. Provide a complete JSON array of existing model IDs from the target installation, including mods. The tool rejects conflicting IDs, duplicate mapped model names, bad names, invalid positions and static pet export. It does not check collisions with existing *names*, actual model ID limits, DFF/TXD/COL presence, game configuration or correctness of the supplied inventory. The optional IDE/IPL files are review-only text drafts for GTA SA classic, with one mesh, no LOD, and basic flags; verify orientation and flags against the target game. Static IPL instances may be CBuilding, not CObject, so the binding controls will not see every mapped prop. Do not append these drafts to gta.dat or replace game archives automatically. Back up the entire installation and saves; integrate authorized converted assets into a separate test copy using compatible tooling. Confirm model and collision loading, visual placement, interiors and streaming one object at a time.
Format references: https://www.grandtheftwiki.com/INST and https://www.grandtheftwiki.com/OBJS .

## Native binding controls
In Tools > Living World - House Party > Household objects and pets:
1. Set house centre, mark a nearby station, add the virtual household item. Walk to a real loaded dynamic object of the correct type; enter its exact GTA model ID.
2. Select Bind selected item to matching loaded object. Up to 32 simultaneous bindings; object refs stored in fixed array slots and registered through CEntity safe references. One object per item and one item per object; no raw pointers in JSON. User must verify the model corresponds to the catalog item.
3. Request native ambient action beside bound object. Same-area, range, player and task guards apply. Existing runtime may accept a sit/chat/look task according to the station. No completion acknowledgment or physical state mutation. Existing virtual state controls remain separate.
4. Bindings are discarded on reset, deserialize, deletion, leaving house/area, active mission, wanted level, invalid model or object loss. Rebind manually when returning. Engine lifetime and full MSVC compatibility still need verification.

## Next stages / acceptance
- Export finished DFF/TXD/COL, verify map files and navigation; use physical furniture adapters with safe engine callbacks.
- Build actual opening/closing door and drawer animation with obstruction checks, material glass break/repair and physical dishes; do not mutate unrelated engine objects.
- Rig dog/cat and author IFP animations, animal navigation, feeding, play and sleep. Connect food bowls and inventory to pet actions.
- Add native cooking, audiovisual TV/console/cinema, working plumbing and appliances, cleaning, utilities/expenses, staff jobs, security, guest schedules and garage integration.
- Validate a Windows x86 full build, debug menu, save/reload, mission transitions, streaming, frame rate and 12–24 guests with CJ.

Python tests cover source mesh indices, bounds, PNG signature, transform, plan validation, ID conflict and pet export rejection. These are not game acceptance tests; C++ binding code has not been compiled or run locally in the game. Keep draft until CI and manual acceptance succeed.
