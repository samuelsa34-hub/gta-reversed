# Living World — transport catalogue beyond 1,350

This update adds **1780 distinct catalogue names/keys** (1600 road-vehicle entries selected from VehiclesDB, 180 Living World transport and facility candidates). It preserves the separate 188 native replacement-slot entries and the 21 previously imported source/prototype models; these counts overlap and must not be added as unique playable vehicles. Names include historic and contemporary vehicles; the compact upstream dataset has no model-year field. No colour variants were generated. No new native IDs or additional playable assets are claimed.

## Counts

- helicopter: 26
- buggy: 31
- watercraft: 8
- jet-ski: 3
- amphibious: 18
- quad: 2
- aircraft: 22
- bicycle: 3
- fighter: 35
- hovercraft: 1
- bomber: 12
- carrier: 3
- military-aircraft: 16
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

Target if ALL 1780 logical catalogue entries become new independent native models while keeping 212 original slots: minimum 1992 model-info entries, plus compatible IDs and other stores. This is capacity arithmetic only, not a proven working engine limit. First establish a relocated owned vehicle-info store and hook all native references including un-reversed executable paths. Then inventory occupied DFF IDs across all loaded IDE/IPL files; plan free IDs, validate model/texture/collision budgets, handling/vehicle audio entries, model class, traffic groups, garages, save formats, mission scripts and all fixed-size arrays. Use staged stress tests (16, 64, 256, 512, 1,024, 1,350+ additional native models) with load/unload, save/reload and mixed traffic. No in-place limit edits or external ASI injection are made here. Fastman92 Limit Adjuster is a reference for required subsystem coverage, not an assumed compatible dependency.

## What still needs to happen

Obtain or create individually authorized native DFF/TXD/rig/collision assets for the target names; convert and test one by one. A source GLB/OBJ is not a playable GTA vehicle. More than 1,350 logical names are now represented, but actual native expansion and live Windows validation remain blockers. Horse riding stays a separate animal system.

## Buggy and side-by-side transport

The dedicated buggy category has 31 entries, including beach buggies, sport and recreational side-by-sides, utility SSVs and one fictional rallycross design. Existing BF Injection (424) and Bandito (568) are research donor hints, not new IDs; 504 is an experimental race-design hint. Four-seat and utility designs have no assigned donor until cabin geometry, seat dummies and native classes are verified. No handling, collision, suspension, roll cage, passenger capacity or model asset is changed by this catalogue update. Keep the quad class separate. Source references are listed in expanded_catalogue.json.

## Aviation and fictional military facilities

See `LIVING_WORLD_NAVAL_AIR_FACILITIES.md` for the portable gameplay prototype and native integration blockers. The ICON A5 is classified amphibious; F-22, Rafale and B-2 have no presumed compatible donor. Carriers are fictional facility candidates, not native boat IDs.
