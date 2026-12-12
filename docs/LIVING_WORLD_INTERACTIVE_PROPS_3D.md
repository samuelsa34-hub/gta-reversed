# Interactive props source pack V0.1

This branch builds on building object state PR #42. The checked-in self-contained
glTF 2.0 contains 49 original low-poly mesh variants (4,836 triangles total),
14 materials and seven state mappings. No third-party game assets are bundled.
The gallery separates assets spatially for review; mesh coordinates are local
metres, Y-up. Use mesh names, not gallery node transforms, for export.

| State kind | Source models |
|---|---|
| Door | door_closed / door_open |
| Window | window_closed / window_open |
| Cabinet | cabinet_closed / cabinet_open; storage_crate is an optional contents proxy |
| Light | light_off / light_on |
| Television | television_off / television_on |
| Chair | chair; occupied state requires a ped/animation, not a second chair |
| Bin | bin_empty / bin_full (nonempty proxy, not a count-specific fill level) |

Additional assets cover reception/office/archive furniture, radio console,
staff lockers, equipment cases, garage workbench, tool cart, tyre/wheel,
fuel pump, service lift, parking barrier, hospital furniture, checkout and
retail display, restaurant furniture, school/library, cinema, luggage cart,
park bin, pet bowl, switch and fire extinguisher.

## Review and validation

- Open assets/living_world/interactive_props/props.gltf in Blender's glTF importer.
- Run `python tools/living_world/validate_interactive_props.py` from the checkout.
- `BuildingObjectVisuals.h` maps logical states to source mesh names without
  inventing native model IDs. The glTF extras contain bounds and example anchors.
- All source meshes were created for this branch. Shapes are blockout-grade;
  no photorealistic textures, skeletons or moving-part rigs are included.

## Native integration acceptance gates

1. Export individual named meshes in the game's RenderWare DFF format using
   a compatible exporter, convert Y-up to the game's coordinate convention,
   and prepare TXD materials and per-state COL collision geometry. The source
   AABBs are only bounds, not door-opening collision meshes.
2. Allocate verified unused model IDs and build IDE/IPL or native spawning
   descriptors for actual world placements; do not overwrite stock assets.
3. Link a loaded native object to its building/object ID. Resolve the name
   returned by SourceMesh only through the verified model registry. Preserve
   transforms and entity lifetime; keep the prior model on failure.
4. Implement native animation, collision changes, light/audio effects, player
   interaction and persistence. Test in game, including unloading and re-entry.

This branch does not claim to implement these gates. It does not merge sibling
PRs #37/#41, construct the 30 police facilities, or supply vehicle-specific
moving parts and animal skeletons. The existing household asset work is separate.
