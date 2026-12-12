# Living World — large estate 3D blockout V0.1

Original procedural geometry: no extracted Rockstar models or external textures. No separate redistribution license has been selected; see LICENSE.txt for provenance. This is a **real 3D blockout**, not an installed GTA map or a photorealistic finished mansion.

## Open the model
- `generated/estate.glb`: complete binary glTF 2.0 scene, six named zone meshes, 17 materials, 9,216 triangles. glTF uses Y-up; the OBJ and manifest use Z-up metres. Import in Blender, or use a glTF viewer.
- `generated/all.obj` and `estate.mtl`: complete editable render geometry (keep files together). Alternatively import only site, ground, first, second, roof or garage OBJ.
- `generated/*.collision.obj`: separate simplified collision candidate surfaces, NOT RenderWare COL files. The all.collision.obj combines them. Avoid importing combined and zone geometry together.
- `generated/estate.json`: room, door, parking and station coordinates, 48 non-overlapping XY markers, all 24 existing HouseStation names.
- `floorplans.svg`: schematic generated from the same manifest.
- `generate.mjs`: dependency-free Node.js 18+ source. Run `node generate.mjs` to regenerate geometry, material, manifest and GLB. Optional output directory as argument.
- `import_blender.py`: optional helper imports the GLB and adds station and parking empties in a new Blender file. Run in a disposable scene, e.g. `blender --background --python import_blender.py -- /path/new_estate.blend`. It refuses an existing output filename. Blender was not available for execution during this turn.

## Architectural decisions (provisional)
Site 120 x 100m, villa 60 x 36m, 4m floor spacing, three occupied levels plus roof terrace. 6,480 square metres nominal gross villa floor area before openings and walls; garage 1,080 square metres. 30 main rooms; ground: cinema, gym, gaming, lounge, spa/sauna, kitchen, dining, music/bar, living, garage lobby. First: CJ suite, six guest suites, staff rest, library, private suite. Second: seven lieutenant offices, meeting room, CJ office and security room. 20 x 12m pool, barbecue, ball court, pet area, garden, roof terrace. Garage 12 bays, 8m entry, side link to villa. Furnishings are deliberately coarse blockout volumes, not detailed interactive props.

## Validation performed
Generator executed in JavaScript and checked 48 markers, all 24 station types, distinct XY positions (current HouseActivityPolicy restriction), maximum radius/height, support and clearance, doorway width sampling, parking bay samples, central driving aisle, and stair tread counts/rises. GLB header, buffer ranges and index/triangle counts checked. These are geometric checks, not pathfinding/collision tests. The OBJ collisions are box surfaces with separate pieces, not a fully welded production collision mesh. Stairs have tread geometry; GTA may need simplified ramps. Furniture, pool and station markers are visual / staging aids; swimming, beds, console, cooking and dog AI are not added by these files.

## GTA integration next
1. Select an actual safe map site or custom streamed interior; confirm terrain, game area, entrance and road access. The local origin is intentionally unplaced. Do not copy raw local XYZ into the live map.
2. Import in Blender, review scale and traverse layout; divide into streaming objects with local pivots, UVs and original texture atlas. Export GTA SA-compatible DFF and TXD with suitable RenderWare tooling and verify material/texture limits.
3. Build and optimize native COL collision models; add LOD and define IDE/IPL or native streaming placement using unused IDs. Validate stairs, doors, floors, pool water and exterior terrain collision. Do not overwrite base-game assets.
4. Transform manifest coordinates to selected world anchor/rotation/area and import through validated runtime APIs. Link the 48 staging positions to real reachable stations and the existing house/director modules. Multi-storey NPC pathfinding, native path nodes or bounded waypoint routes need separate work.
5. Test CJ traversal, vehicle maneuvers, 12/24 guests, release behavior, memory/streaming and save/reload. Add real decorative models and interactive props after the blockout passes.

No DFF/COL/TXD/IPL/IDE is claimed or included. No changes to the game executable, original branches, GTA map or saves. The V0.3 compile/correction track is intentionally separate.
