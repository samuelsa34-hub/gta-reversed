# Living World — record parking at a different location

The old UI required the registered car to be within 35m of the **old** recorded
position, preventing a vehicle from being moved to another garage. Worse, model
ID alone was treated as if it confirmed the vehicle's identity.

This fix records the car's new position **at any finite world coordinate** when:
- CJ is in the **exact same live CVehicle instance** used to register that record;
- that vehicle is still safely referenced by the debug module, not destroyed;
- the vehicle is stopped, not in a mission, and its model still matches;
- the same record is selected in the F7 garage UI.

The binding uses GTA Reversed's CEntity registered-reference mechanism so
destroyed vehicles null the pointer. The reference is released on deregistration,
deserialization and module destruction. It is intentionally **runtime-only**:
after reloading a game or the debug state, a saved record cannot be assumed to
refer to any live car just because its model ID matches. In a new session, old
records are viewable but cannot be parked again without a future stable identity
system; register a new record for an in-session physical car.

This changes **parking metadata only**. It does NOT physically store, lock,
protect, spawn or retrieve a vehicle from the game garage.

The portable registry and parking policy tests cover wrong-identity rejection,
long-distance relocation, mission/velocity/model validation and non-finite
coordinate rejection. Full Windows/MSVC game build and in-game validation are
still required.
