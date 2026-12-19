# Living World — Vehicle workshop and vehicle-type rules

## 1. Vehicle-type rules (fix)

In GTA SA, helicopters, planes, quads, monster trucks and trailers all derive from
`CAutomobile`, so `CVehicle::IsAutomobile()` is true for every one of them. Living World
now classifies vehicles on (type, sub-type) (`VehicleRolePolicy.h`) before giving any
road-AI order:

| Vehicle | Convoy leader | Escort | Chauffeur / boarding / pickup / fleet | Storage |
|---|---|---|---|---|
| Car, van, truck, bus, quad, monster truck | yes | yes | yes | boot 60, glovebox 4, roof rack 20 |
| Motorbike | yes | yes | no | saddlebags 8 |
| Bicycle (BMX, bikes) | no | no | no | none |
| Boat | no | no | no | hold 40 |
| Helicopter | no | no | no | hold 30 |
| Plane | no | no | no | hold 60 |
| Train / tram | no | no | no | none |
| Trailer | no | no | no | hold 200 |

The escort search also ignores vehicles more than 6 m above or below CJ, so a police
helicopter flying overhead is never picked. GTA SA has no jet ski; the nearest are boats.

## 2. Vehicle workshop (F7 → Tools → Living World - Vehicle Workshop)

The window targets CJ's current vehicle, or the nearest vehicle he stands next to.
Available actions depend on where CJ stands: front (bonnet), rear (boot), left/right
side, on the roof, or inside.

**Exterior:** lock/unlock, wash, repaint (colours 0-126), full repair (toolkit), engine
repair from the bonnet (toolkit).

**Doors, glass and wheels (cars):** open/close the nearest door, bonnet or boot; rip it
off; refit it (toolkit); roll a window down/up; crack then shatter the windscreen;
replace it (toolkit); puncture the nearest tyre; change the nearest wheel (uses a spare
wheel from the vehicle).

**Inside:** engine on/off, lights (auto / forced on / forced off), siren (emergency
vehicles), all windows down/up, glovebox.

**Storage (boot, glovebox, roof rack, saddlebags, holds):**
- CJ's current weapon with its ammo (taken from CJ; given back on request, never
  replacing a different weapon in the same slot);
- CJ's cash (taken from and given back to CJ's real money);
- inventory items: drugs, sports gear (basketballs...), toolkit, spare wheel, shovel, misc;
- bodies: a dead ambient NPC next to the boot can be loaded (the ped is removed from
  the world), unloaded elsewhere (a dead ped of the same model is placed), or buried
  behind the vehicle with a shovel and dug up later (burial sites listed per session).

Every physical job is timed (4-12 s); CJ crouches where it makes sense, and the job is
cancelled if he walks more than 2.5 m away, gets in a vehicle, dies or a scripted
mission starts.

## 3. Safety limits

- Only already-dead ambient NPCs (`PED_GAME`) can be loaded: never the player, never a
  ped owned by a mission script, never anyone in a vehicle.
- Everything is disabled during scripted missions.
- A vehicle holding cargo becomes a mission vehicle so the streamer does not delete it;
  it returns to its original ownership once empty.
- **Session only:** cargo, burial sites and progress are not saved; cargo is lost if the
  vehicle is destroyed (the window says so) or the game is restarted.
- Drugs, basketballs, tools, shovels are inventory records, not 3D objects; there is no
  digging animation beyond crouching.

## 4. In-game checklist

1. Escort search near a road with a police helicopter overhead: the helicopter is not picked.
2. "Register CJ's current car" as a passenger in a boat / helicopter: refused with a message.
3. Puncture a tyre, put a spare wheel in the boot, change the wheel: the tyre is fixed and the spare is gone.
4. Rip off a door, put a toolkit in the boot, refit it.
5. Crack then shatter the windscreen; replace it.
6. Store a pistol, walk away 20 m, come back, take it back: same ammo.
7. Stash $500, check CJ's money drops by $500; take it back.
8. Kill an ambient NPC, load the body, drive away, unload it: a dead ped of the same model appears.
9. Bury a body with a shovel; dig it up again from the burial list.
10. Leave a car with cargo, drive far away, come back: it is still there.

## 5. Two complementary tools (merged from #32 and #33)

| | Garage (F7 → Living World - Garage, from #32) | Vehicle Workshop (from #33) |
|---|---|---|
| Cargo | Virtual items, **saved** in DebugModules.json | CJ's **real** weapons, money and dead bodies, **session only** |
| Access | Exact registered car, boot really open (≥75%), car unlocked | Where CJ stands: front, rear, sides, roof, inside |
| Vehicle | Lights, engine, projectile protection, colours, repairs, bays, virtual purchase/resale | Doors, windows, windscreen, tyres, wheels, wash, repaint, repairs, siren |

- Both use the same vehicle-type rules: physical access, purchase/resale, chauffeur and fleet are cars only.
- A car kept in the world by the Workshop because it holds cargo is not treated as a script vehicle by the Garage (`IsKeptForCargo`), so both tools can open the same boot.
- A car holding real Workshop cargo cannot be sold in the Garage (it is a mission vehicle while loaded): empty it first.
