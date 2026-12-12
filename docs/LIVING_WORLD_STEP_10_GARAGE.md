# Living World — Step 10A: parking spot metadata

In F7 > Tools > Living World - Garage, select an existing registered car and click
**Mark current car parked near saved spot** while CJ is in that car. The vehicle
must be stationary, not in a mission, match the registered model, and be within
35m of the last recorded position. The updated 3D position and parking flag
are serialized into DebugModules.json, and the flag can be cleared.

This does not create physical garage interiors, freeze or lock the live vehicle,
spawn a lost car, protect it from traffic cleanup, or persist the GTA entity
into a save slot. It is the first tested parking rule on which a physical garage
provider can be built later. Old data without a parked flag remains compatible.
