# The tree-points table: its column contract

An import of a bundle that ships `unreal.foliage_points` makes one data table,
`<ContentRoot>/<identity>/Landcover/DT_TreePoints`, with one row per point named `Tree_<index>`
(both from `MantlePlaceImportNaming`). Its row type is `FMantlePlaceTreePointRow`, in the Runtime
module so a cooked build can still load the table.

**The columns are the row struct's property names, and they are the contract.** A PCG graph reads the
table with Load Data Table and binds each attribute by name; a Blueprint reads the same names off a
row. A name changes only by a deliberate edit to this file, the struct and
`FMantlePlaceTreePointsLogic::ColumnContract()` together, and `MantlePlace.Import.TreePointsLogic`
fails when the struct and the contract disagree. A re-import replaces the table
([ADR 0002](../../docs/adr/0002-import-identity.md)), so a changed column is a clean break with no
migration.

## Columns

| Column | Type | Unit and frame | Meaning |
| --- | --- | --- | --- |
| `Position` | vector | engine cm, the Local Projected Frame: North is +X, East is +Y, the AOI centroid is the origin, or the bundle's offset from the level's first import when the level holds one (`generated-content.md`) | Where the point is. Z is the ground elevation in cm when `bGroundKnown`, else 0 |
| `FoliageType` | enum `EMantlePlaceFoliageType` | none | What the platform classified the point as: `Tree` or `Shrub` |
| `HeightM` | float | metres, a height above ground | The canopy height as published (the CHM local maximum at the point) |
| `HeightCm` | float | engine cm | `HeightM` in the unit a scatter places in |
| `CrownRadiusM` | float | metres | The crown radius as published |
| `CrownRadiusCm` | float | engine cm | `CrownRadiusM` in the unit a scatter places in |
| `GroundZM` | float | metres, orthometric (EGM2008) | The ground elevation under the point as published; 0 where it was not measured |
| `bGroundKnown` | bool | none | False when the CSV's `ground_z` cell was empty, which the platform writes where the DEM had no data under the point |

### What "decoded" means here

- **`FoliageType` is read, never derived.** The CSV's `foliage_type` column is read only where the
  manifest names the vocabulary its values come from (`landcover.tree_points.foliage_type_vocabulary`,
  MPB 1.2.0); a manifest that names none has no such column and every point is a `Tree`. A value the
  vocabulary does not contain reads as `Tree`, and the vocabulary id itself is not judged, so a value
  this build knows keeps its meaning under a vocabulary it was not taught. Values match exactly.
  Nothing is inferred from `HeightM` or `CrownRadiusM`. The rule is
  [`spec/format-2.md`](../../spec/format-2.md) section 4.4, and corpus case
  `manifest.foliageTypeUnknownValue` binds it for both hosts.
- **The centimetre columns are a unit change, not a derived value**, the one `Position` already
  makes. The metre columns stay as the platform published them.
- **`bGroundKnown` exists because 0 is a real elevation.** A graph that snaps trees to the ground
  should do it for the rows where `bGroundKnown` is false rather than plant them at sea level.

## The scatter that binds it

The plugin ships one consumer of the contract: the foliage scatter, opt-in through **Project
Settings → Plugins → Mantle Place → Foliage → Generate a foliage scatter on import**. With it on, an
import builds `<ContentRoot>/<identity>/Landcover/PCG_TreeScatter`, a three-node PCG graph: Load Data
Table on this table, the plugin's **Mantle Place Tree Scatter** node, and a Static Mesh Spawner that
picks each point's mesh by the `Mesh` attribute the scatter node writes. The graph is built in code
at import rather than shipped as an asset, so every order's graph carries that order's own table and
rasters.

With the scatter off, the default, the import log and summary say so, give how many tree points
were written to this table and name the setting above. The excluded land-cover classes, the minimum
and full-density canopy heights and the density are project settings beside the mesh sets; every
rebuild writes them onto the scatter node, so an edit on the node is rebuilt away at the next import.

The scatter node reads `Position`, `FoliageType`, `HeightCm`, `CrownRadiusCm` and `bGroundKnown` by
these names (`MantlePlaceTreeScatterColumns`, which `MantlePlace.Import.FoliageScatter.Columns` holds
to `ColumnContract()`), and the decoded coverage rasters the same import made:

- **`water_mask` and `worldcover` exclude.** A point on a water texel, or on a land-cover class the
  project settings' excluded list names (snow and ice, permanent water by default), is dropped. Built-up land
  (class 50) is not on the default list, so street trees stand; a user adds 50 to drop them.
- **`canopy_height` modulates trees, not shrubs.** A tree where the canopy reads at or below the
  node's minimum is dropped, the keep chance ramps to one at its full-density height, and a row with
  no `HeightCm` takes the canopy's height. The ramp's heights are project settings, not published
  values.
- **The mesh set is the user's.** The Tree meshes and Shrub meshes project settings, defaulting to
  the engine's own basic cone and sphere so the default ships no third-party asset. Each instance is
  scaled to its row's height and crown and stood on the ground: `Position.Z` where `bGroundKnown`,
  else a trace down onto the terrain.

A raster the bundle does not ship filters nothing, and the import log says which. Where it lands and
how a re-import removes it is [`generated-content.md`](generated-content.md).

### Mapped trees lead

A bundle that ships `Basemap/Vegetation.gpkg` (MPB 3.1) has its mapped trees and shrubs placed
first, and the canopy points fill in only where no mapped tree stands. The scatter must be on and
the table imported; a bundle without the file scatters exactly as before.

- **Every point of the `trees` and `shrubs` layers gets an instance.** Only the AOI bounds them: the
  water mask, the excluded land-cover classes, the canopy ramp and the density do not apply. The
  `rows`, `hedges` and `areas` layers are not placed.
- **A canopy point inside a mapped crown is not placed.** The crown's radius is the canopy point's
  own `CrownRadiusCm`, else the mapped tree's height times the **Mapped crown radius per height**
  project setting.
- **Height:** the point's `height_m`, else the canopy height at its trunk, else the **Mapped tree**
  or **Mapped shrub default height** project setting.
- **Mesh:** by `leaf_type`, from the four optional broadleaved and needleleaved tree and shrub mesh
  lists in project settings; an empty list, or no leaf type, falls back to the Shrub meshes for a
  shrub and to the Tree meshes. A 3D point stands at its own elevation, a 2D one is traced onto the
  terrain.

The file is `database` content, so the mapped trees are ODbL; the canopy scatter is not. The two are
combined only in the level. `MantlePlace.Import.FoliageScatterLogic.MappedTrees`,
`MantlePlace.Import.MappedTreesGpkg` and `MantlePlace.Import.MappedTreesHandover` cover them.

## Which trees the table holds: the level

The table holds one published level of the tree points, chosen by the project setting
**Tree points level** (Project Settings, Plugins, Mantle Place, Foliage; MAX by default). The bundle
publishes the levels in `foliage_points.levels` and the plugin reads the one asked for as stated and
never derives one. A MED or MIN stated as `cut: {rows: N}` takes the first N rows of the one ranked
tree file the bundle ships (a row's number is its rank), checked against the one digest that file has.
A bundle older than MPB 2.0 states them as pointers to a file each, and those are read from that file,
against its own digest, count and frame. `same_as` is followed one hop. A level the bundle does not
publish imports MAX, and the import log says so. `MantlePlace.Import.TreeLevelLogic` covers both shapes.

## What is not a column, because the platform does not publish it

The plugin applies published values and never derives them, so a graph that wants any of these cannot
have it from this table until the manifest carries it. Each is a request against the bundle manifest.

- A per-point density, or a canopy-cover figure: the layer publishes a point per detected crown and
  no density attribute.
- A species, genus or any taxon below `Tree` and `Shrub`. The vocabulary is two values wide.
- A crown base height, a trunk height or a crown shape. The layer publishes one height and one
  radius.
- A foliage-type vocabulary on `unreal.foliage_points` itself. It is read today from
  `landcover.tree_points`, the only place the format publishes it.
- The `truncated_to_tallest` marker on this host's own pointer, which says the platform capped the
  layer. `landcover.tree_points` carries it and this host does not read it (`HPS-33`).

The frame and row-count checks that decide whether the table is made at all are unchanged; see
[`standard-map.md`](standard-map.md) for `HPS-32` and `HPS-53`.
