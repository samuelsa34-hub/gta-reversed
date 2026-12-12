# Living World — transport catalogue beyond 1,350

This update adds **1643 distinct catalogue names/keys** (1600 road-vehicle entries selected from VehiclesDB, 43 air, water, cycle and quad candidates from the existing Living World catalogue). It preserves the separate 188 native replacement-slot entries and the 21 previously imported source/prototype models; these counts overlap and must not be added as unique playable vehicles. Names include historic and contemporary vehicles; the compact upstream dataset has no model-year field. No colour variants were generated. No new native IDs or additional playable assets are claimed.

## Counts

- helicopter: 10
- watercraft: 8
- jet-ski: 3
- aircraft: 17
- quad: 2
- bicycle: 3
- bus: 40
- car: 950
- moped: 60
- motorcycle: 350
- truck: 100
- van: 100

## Data and UI

A pinned VehiclesDB release 2026.12.2, commit 3014ec614bb8b3dc4f2937558c9cbff5044bdd5a, is used under CC BY 4.0. Selection is balanced by class and preferred makes, deduplicated by ASCII-normalized display name, sorted by stable source key. Source and modification notices are in expanded_catalogue.json; full upstream LICENSE and ATTRIBUTION.md are preserved under tools/modern_vehicles/vehiclesdb. Vehicle data by VehiclesDB (https://vehiclesdb.com). The C++ garage browser searches make/model, category and logical key. It never submits those keys to native spawn functions. The old 188 native replacement catalogue remains available.

## Native engine work required

Audit of the current branch:
- source/game_sa/Models/ModelInfo.h: NUM_VEHICLE_MODEL_INFOS = 212, NUM_MODEL_INFOS = 20000.
- source/game_sa/Models/ModelInfo.cpp: vehicle store uses StaticRef at 0xB1F650. Merely changing 212 would reinterpret fixed executable memory and may corrupt adjacent storage.
- source/game_sa/FileLoader.cpp: LoadVehicleObject calls AddVehicleModel; initialization, failure handling and shutdown need coordinated hooks.
- source/game_sa/Streaming.h: resource ranges are separate; collision, TXD and DFF IDs cannot be arbitrarily reused.

Target if ALL 1643 logical catalogue entries become new independent native models while keeping 212 original slots: minimum 1855 model-info entries, plus compatible IDs and other stores. This is capacity arithmetic only, not a proven working engine limit. First establish a relocated owned vehicle-info store and hook all native references including un-reversed executable paths. Then inventory occupied DFF IDs across all loaded IDE/IPL files; plan free IDs, validate model/texture/collision budgets, handling/vehicle audio entries, model class, traffic groups, garages, save formats, mission scripts and all fixed-size arrays. Use staged stress tests (16, 64, 256, 512, 1,024, 1,350+ additional native models) with load/unload, save/reload and mixed traffic. No in-place limit edits or external ASI injection are made here. Fastman92 Limit Adjuster is a reference for required subsystem coverage, not an assumed compatible dependency.

## What still needs to happen

Obtain or create individually authorized native DFF/TXD/rig/collision assets for the target names; convert and test one by one. A source GLB/OBJ is not a playable GTA vehicle. More than 1,350 logical names are now represented, but actual native expansion and live Windows validation remain blockers. Horse riding stays a separate animal system.
