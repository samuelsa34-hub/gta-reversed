# Living World — world asset library V0.2

Original procedural low-poly source geometry. Stacked on PR #43, without merging
the sibling household, vehicle, mansion or transport branches.

| Area | Source mesh entries |
|---|---:|
| Villa household and variants | 101 |
| Villa activity props | 20 |
| Vehicle components and tools | 41 |
| Vehicle state variants | 10 |
| Police room props and six building profiles | 32 |
| Police site-specific shells | 30 |
| Hotels | 28 |
| Airports | 23 |
| Aircraft cabin, cockpit and mechanical components | 36 |
| Aircraft state variants | 5 |
| Other city venues | 19 |
| **Total** | **345** |

67,516 triangles; 20 named material definitions; 11 SVG contact sheets of actual
source geometry. These are prototype meshes, not game screenshots or polished
production art. The six profiles and 30 site variants are architectural shells,
not finished interiors. Some props and state variants intentionally share
geometry. Dog/cat meshes are static, with no skeleton.

## Review
- `assets/living_world/world_library/`: seven OBJ galleries, seven SVG render
  sheets, MTL material file, manifest.
- `assets/living_world/world_library_extra/`: four additional galleries and
  render sheets, MTL and manifest.
- `assets/living_world/world_asset_bindings.json`: source references for the 78
  exact household catalog entries, 24 house stations, ten home devices, 30
  police sites, 12 station rooms, 14 vehicle actions, five service categories
  and proposed airport/aircraft activities. Household catalog names and police
  IDs checked against the existing branch headers.
- Open the SVG sheets to inspect every model. Import the corresponding OBJ into
  Blender with Z-up coordinates (metres). Every model has an object name and
  named component groups; use manifest galleryOffset to recover local geometry.
  Bounds are not native collision meshes. Named parts are not rigged.

## Reproduce / validate (Node.js, no third-party packages)
```sh
node tools/living_world/export_world_assets.cjs /path/to/new/base-directory
node -e "const fs=require('node:fs'); const e=require('./tools/living_world/export_world_assets.cjs'); const b=require('./tools/living_world/world_asset_recipes.cjs'); const x=require('./tools/living_world/world_extra_recipes.cjs'); const out='./world-extra-generated'; fs.mkdirSync(out); for(const [n,s] of Object.entries(e(()=>x(b)).files))fs.writeFileSync(out+'/'+n,s,{flag:'wx'})"
node tools/living_world/validate_world_asset_library.cjs
```
The exporter rejects duplicate names, invalid indices, non-finite vertices and
degenerate triangles, and builds the render sheets directly from geometry.
The 26 published generated files were fetched back and compared with deterministic
export results in two batches. Standalone Node validation script is supplied;
not run in a local checkout. No MSVC build, Blender import or gameplay test run.

## Native integration gates (not implemented)
1. Select the meshes appropriate to each native vehicle or building; stock
   vehicles cannot all share arbitrary body-part dimensions.
2. Recover object-local transforms, define pivots/rigs per part, produce DFF/TXD
   and proper COL collision, LODs, UVs and production textures as needed.
3. Allocate unused model IDs, then verify registry and map placements. Link
   native entities to gameplay objects, preserving reference and streaming safety.
4. Implement native animations, collision changes, visible effects, audio,
   persistence and NPC tasks. The source mapping is not a live runtime adapter.
5. Test each state change, save/reload and streaming transitions in game.
   Missing state variants (e.g. all fragile items, every device on/off),
   full building interiors, complete unique vehicle models, aircraft variants,
   animals' animation rigs and physical placement remain outstanding.

No native model IDs or placement coordinates are invented. No master changes.
