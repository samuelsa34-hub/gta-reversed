# Transport expansion — V0.3

188 native replacement-slot candidates (59 original catalogue entries preserved), plus mutually exclusive alternative designs. This does not install models or extend the original model table. The C++ garage UI displays candidate names, not detected installed assets. The Python staging and IMG build tools accept additional native types only with explicit `--allow-experimental` for flagged slots, and reject incompatible types; review actual vehicles.ide and donor instructions. Some classic installations may use different type strings, which the tool will reject rather than guess.

## Specific requests
- Jet skis use boat donors (452/473), with waterline, seating, wake and animation limitations; no true stand-up rider physics yet.
- Quad uses 471. Bikes, boats, helicopters, planes, trucks and unusual ground vehicles are represented.
- F-35B is a candidate for Hydra 520. Rafale and F-22 are alternatives only; a non-VTOL aircraft must not be presented as a faithful Hydra flight model. B-2 Spirit is an art target only, not a compatible C-17 replacement; dedicated flight class and independent model ID required. No weapon functionality added.
- Horse is an animal, not a disguised motorcycle: rig, animation retargeting, mount/dismount, locomotion and persistence needed.

## External repositories and asset pipeline
See tools/modern_vehicles/asset_sources.json. Use licensed mesh sources, retain credits/license, inspect donor DFF in Blender/DragonFF, preserve native frame hierarchy and named wheel/door/rotor/dummy nodes, keep matching materials and TXD names, export and validate collision and LODs, then stage into a COPY of the game archive. A raw OBJ/GLB is not a native GTA model. Do not copy GTA V assets, inject external ASI patches or assume a limit adjuster supports GTA Reversed.

## Acceptance
Check native model type, loading/unloading, damage, doors, collision, seating, mission behavior, player and AI handling, and garage persistence. Naval and air models need water/airfield checks. No global traffic changes or new add-on IDs are made by this PR. No models from third parties are vendored. Full C++/Windows and live testing pending.
