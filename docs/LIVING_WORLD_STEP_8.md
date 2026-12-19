# Living World — Step 8: vehicle registration and garage metadata

## What exists
The new F7 > Tools > Living World - Garage panel registers **metadata** about the vehicle currently occupied by CJ. Each record contains:
- Stable registry ID, GTA vehicle model index and nickname;
- Case-insensitive unique label plate (A-Z, 0-9 and hyphen, 3-12 characters);
- Garage name / assignment and last recorded world coordinates.

Up to 32 entries can be registered. Entries can be assigned a different garage or removed from the registry. The registry uses the same DebugModules.json serialization mechanism as other GTA Reversed developer tools. Restoring entries rejects malformed, duplicate or out-of-range data transactionally.

**Important:** this does NOT take ownership of an actual GTA vehicle, make it invulnerable, freeze its position, transfer in-game money or spawn/despawn it. It records the metadata for later gameplay integration. Saving the developer-tool metadata file does not create a GTA save-game slot.

## Validation
A new isolated C++20 GarageRegistryTests suite exercises duplicate plate rejection, canonical uppercase plates, invalid coordinates, rename garage, transactional restore, record deletion, unique IDs and a 32-record cap. A local GCC -std=c++20 -Wall -Wextra -Wpedantic -Werror test run passed before publishing.

The Windows GTA Reversed build and live in-game panel still require testing.

## Future work
- Connect stored metadata to persistent vehicle entities via save/reload.
- Add a safe vehicle garage spawn/despawn system with model streaming.
- Implement searchable garage UI, trunk storage and optional fictional resale.
- Develop luxury properties and their garage portals without redistributing original game assets.
