<!-- SPDX-License-Identifier: CC-BY-4.0 -->
<!-- SPDX-FileCopyrightText: Mantle Place LLC -->

# MPB manifest — consolidated changelog

The version history of the bundle manifest, in one place. Before this file, it was scattered across
a producer's source comments, the schema's own description text, and a private decision record.

Published schemas: `https://mantle.place/.well-known/schemas/bundle-manifest/` —
the integer pre-history at `v<N>.json`, the semver era at `<X.Y.Z>.json`. Every version listed here
is still served. The namespace has no directory listing; the index is
[`frozen.lock.json`](https://mantle.place/.well-known/schemas/bundle-manifest/frozen.lock.json),
which names each published version and the sha256 of its exact bytes.

**What is specified, and what is merely recorded.** The semver era is specified: the schema, the
prose in this directory, and the conformance corpus describe it together. The integer era is
**Public pre-history** — served forever, frozen, and summarised below so that a second implementer
can see how the shape arrived where it did, but not specified. Entries below the semver line are
history, not contract.

---

## Semver era

### 3.3.0 — elevation source ladder (additive minor)

A MINOR under [compatibility](compatibility.md) §2 and the admission rule of [`format.md`](format.md) §3: no file added, removed, moved or renamed. The `Elevation/Elevation.tif` catalog entry's `raster` gains one optional field, `rung_attempts`: a list of `{rung, outcome, reason}` in ladder order, present only when a finer elevation source was tried and not used. `rung` names the source (`1m`, `19` for 1/9 arc-second, `13` for 1/3 arc-second, and so on), `outcome` is one of `shipped`, `not_covered`, `void`, `over_budget`, `transient`, `permanent`, and `reason` is a short technical note. A bundle whose finest source shipped has no `rung_attempts`, and a 3.0 reader ignores the field (compatibility §3). The bundle's README and site brief state in plain words which source shipped and why each finer one was not used.

### 3.2.0 — mapped vegetation (additive minor)

A MINOR under [compatibility](compatibility.md) §2 and the admission rule of [`format.md`](format.md) §3: one new subject, and no file removed, moved or renamed. `Basemap/Vegetation.gpkg` and `Basemap/Vegetation.dxf` join the tree: the site's mapped trees, shrubs, tree rows, hedges and vegetation areas from OpenStreetMap through Overture, an ODbL database with the role `database`, in the order's CRS, units and vertical datum. Each file has five layers (`trees`, `shrubs`, `rows`, `hedges`, `areas`) and the columns `id`, `class` and, where present, `species`, `genus`, `taxon`, `leaf_type`, `leaf_cycle`, `height_m`, `denotation` and `start_date`. The pair is optional: a bundle with no mapped vegetation holds neither, and a 3.0 reader finds a 3.2 bundle's pair by its catalog name or ignores it (compatibility §3). The served 3.2.0 schema lists the pair, and it adds the catalog entry key `layer_counts`, the feature count of each layer of a file that holds several, present on the pair. The corpus carries the pair in `bundle.v3Vegetation`.

### 3.1.0 — elevation source and fill (additive minor; text staged)

A MINOR under [compatibility](compatibility.md) §2 and the admission rule of [`format.md`](format.md) §3: one new subject, and no file removed, moved or renamed. `Elevation/Source.tif` joins the tree: a georeferenced raster of which source each elevation pixel came from, with the band `source` and the codes 0 nodata, 1 the finest source, 2 a flat water plane and 3 land filled from a coarser source. `Elevation/Elevation.tif` gains four optional fields, present only on a DEM with a fill: `fine_coverage_fraction`, `land_fill_fraction` and `water_fill_fraction`, each a share of the site's pixels from 0 to 1, and `water_fill_level_m`, the height of the flat water plane in metres in the DEM's vertical datum, present only with a water fill. The served 3.1.0 schema lists `Elevation/Source.tif`; the format text's file table does not carry it yet.

### 3.0.0 — one subject tree, one name per file, every file promised (major; text frozen, schema to follow)

The second major of the semver era. It removes, moves and renames files and manifest members, which [compatibility](compatibility.md) §2 defines as a MAJOR, and it is the version from which the 3.x promise (compatibility §8) holds. [`format.md`](format.md) describes it whole; this entry lists what changed and what a 2.x reader does about it. The text is frozen when it merges; the 3.0.0 schema and the corpus's 3.x cases are published after it, and the schema is served at `3.0.0.json` and listed in the freeze ledger once it is. Bundles delivered at 2.x keep their version and are never repackaged; their text is [`format-2.md`](format-2.md).

**What a 3.0 bundle is.**

- **Seven one-word subject folders, no subfolders,** and a root that holds only `Readme.md` and `Manifest.json` ([`format.md`](format.md) §1). `Metadata/` and `Drawings/` go; `Features/` becomes `Basemap/`; `LandCover/` becomes `Landcover/`; `Materials/` is new.
- **Six naming rules** ([`format.md`](format.md) §2): one word, first letter capitalised, no acronyms, hyphens, numbers or suffixes; countable things plural and continuous things singular; the same data in another format shares its name. No name carries a level, a unit, a frame or a CRS.
- **One promise and the admission rule** ([`format.md`](format.md) §3). Every file in the tree is promised for the life of 3.x. A file joins only if it is a new subject, or a host-ready copy some host can neither read nor derive. The canonical and courtesy split of 2.0 is retired.
- **Formats** ([`format.md`](format.md) §5): every vector layer is a GeoPackage and DXF pair, in 3D where the data has heights, except the tree points (GeoPackage and CSV); every host-ready raster is PNG.
- **Units by extension** ([`format.md`](format.md) §4): georeferenced files (tif, gpkg, dxf, landxml, ifc) in the order's CRS and units; host-ready files (glb, usdz, obj, png, csv) in one local site frame in metres. The manifest states both frames once.
- **Precision per file** ([`format.md`](format.md) §6, §7): each file's data type, scale and no-data value are stated, so no reader depends on a scale tag. Slope is stored to tenths of a degree, aspect to whole degrees, canopy height to whole metres; elevation and imagery are lossless.
- **Three levels, Max, Med and Min** ([`format.md`](format.md) §8). RAW is retired. One level per download, the same names at every level; host-ready files carry the level and georeferenced files are identical in all three downloads.
- **The manifest** ([`format.md`](format.md) §9): at the root as `Manifest.json`, public facts only, one generated catalog that states each file's count (rows, features, triangles or pixels), the download's level stated once, the files a bundle does not hold listed with their reason, and **no per-host block**. Each value a 2.x plugin read from a host block has a neutral home or is dropped ([`format.md`](format.md) §13).
- **The zip** ([`format.md`](format.md) §10): members are DEFLATE-compressed.
- **Extras** sit beside the bundle, outside the standard: the Site Brief, the plan sheets and the terrain tiles. The manifest names none.

**What a 2.x reader does.**

- **Tell the majors apart by where the manifest is** ([compatibility](compatibility.md) §1): `Manifest.json` at the root is 3.x, `Metadata/manifest.json` is 2.x or 1.x. A 2.x reader finds no `Metadata/manifest.json` in a 3.0 bundle; one that finds a root `Manifest.json` should refuse it as a newer major (compatibility §3).
- **Find each file by its name in the catalog,** not by a `layout` pointer or a host block. A name the catalog lacks is a file the download does not hold.
- **Rebuild what left from what stayed** ([`format.md`](format.md) §12): Shapefile, the SVG sheets, NDVI, the STAC Item, the geographic and projected GeoPackage twins, the surface points file, the `-Engine` files, the engine PNG copies of slope, aspect, hillshade, NDVI, canopy and land cover, and the RAW, `-Med` and `-Min` suffixed files each have a line naming the 3.0 file it comes from and the one step that derives it.

**The bundle check.** The corpus's `bundle` group gains the 3.0 cases (`bundle.v3*`), and `mpb validate` holds a bundle whose manifest is `Manifest.json` at the root to its tree, its names, its one level and its catalog ([`conformance.md`](conformance.md) §7), and to the 3.0.0 schema once that is served.

**The reader cases.** The corpus's `reader` group says, for each 3.0 bundle of the `bundle` group and for a 2.x bundle and a refused major, exactly what a correct reader finds: which files, each file's family, frame and stated count, the download's level, and what it skips and why ([`conformance.md`](conformance.md) §4).

**Settled by the dry run before the freeze** ([file-by-host table](file-by-host.md)): `Basemap/Pavement`, `Records/Habitat`, `Landcover/Landcover.dxf` and `Elevation/Slope.dxf` joined the tree; `Trees` stays a GeoPackage and a CSV; `Roads.csv` carries each road's name; `Terrain.obj` stays, written Y-up with its unit in the Readme, beside a `Terrain.mtl` that points at the bundle's imagery; `Materials/Water.png` is the water coverage; and the Basemap DXFs in the order's CRS and units, `Imagery.tif`'s fourth band as near-infrared and every DXF with its attributes are conformance requirements ([`conformance.md`](conformance.md) §7).

**Added after the freeze, before the schema is served: railways** (additive). `Basemap/Railways.gpkg` and `Basemap/Railways.dxf` join the tree, which now holds seventy-one files ([`format.md`](format.md) §1, §6): the railway centrelines, with their class and name, from the same Overture transportation segments as `Roads` and an ODbL database like them, held only where the AOI has rail and otherwise listed as not held. The `vector.layers` vocabulary gains `rail` ([`format-2.md`](format-2.md) §6.3), and the corpus carries it in `manifest.vectorLayerVocabulary`; the `road` layer still holds road segments only. A reader that finds files by their catalog names and ignores a layer name it does not know (`manifest.vectorLayerUnknownName`) needs no change; `mpb validate` admits the pair, and the full-bundle cases (`bundle.v3Full*`, and the reader cases built on them) hold it.

**Added after the freeze, before the schema is served: the COLLADA site scene** (additive). `Site/Site.dae` joins the tree, which now holds seventy-two files ([`format.md`](format.md) §1, §6): the site as a COLLADA scene, host-ready and built at each level like `Site/Site.usdz`, for hosts that read COLLADA and not glTF or USD. `mpb validate` admits it, and the corpus carries it in `bundle.v3SiteCollada`.

### 2.2.0 — where a heightmap sits on the shared vertical ladder (additive minor; published and frozen)

Two optional members are added to the 16-bit grayscale `value_mapping` of a file entry, a MINOR under
[compatibility](compatibility.md) §2. Nothing is removed, re-typed or re-meant, and a 2.0 or 2.1 reader
ignores them as unknown members. [`format-2.md`](format-2.md) §6.8 explains them; the schema owns the
member-level wording, and where it and this entry differ the schema is right.

- **`vertical_tier`**, on a heightmap only: the rung of the shared vertical ladder the PNG is encoded
  at, which fixes its step (`quantization_step` states that step). Two tiles of one tier share one code
  lattice, so imported at one Z scale they differ only by a whole number of steps.
- **`vertical_grid_index`**, with `vertical_tier`: the heightmap's `min` expressed in whole steps, on a
  grid whose zero is 0 m in the vertical datum. A pixel code stands for one lattice line of that grid,
  and the same height has the same line in every tile of the tier.

What a reader does differently: a reader that places two heightmaps against one another, a landscape
tiled over several, reads both members and lines the tiles up by `vertical_grid_index` and not by each
file's own `min` and `max`. A heightmap built before 2.2.0 carries neither, is stretched over its own
relief, and a reader decodes it by `min` and `max` as before. A reader that does not tile ignores both.

### 2.1.0 — the reflectance encoding of a Sentinel-2 raster (additive minor; published and frozen)

Two optional members are added to `imagery`, a MINOR under [compatibility](compatibility.md) §2.
Nothing is removed, re-typed or re-meant, and a 2.0 reader ignores them as unknown members.
[`format-2.md`](format-2.md) §6.4 explains them; the schema owns the member-level wording, and where it
and this entry differ the schema is right.

- **`imagery.reflectance_scale`** and **`imagery.reflectance_offset`**, which say how the stored
  values of a Sentinel-2 imagery COG map to reflectance: `reflectance = value * reflectance_scale +
  reflectance_offset`. Both are numbers, or null when the raster declares no encoding, and a null
  offset reads as 0. They are absent on NAIP, whose pixels are already display values.

What a reader does differently: a reader that stretches a Sentinel-2 raster by `display_stretch`
reads the offset first. The stretch is stated in reflectance after the offset comes off, so applying
it to the stored values and ignoring the offset renders a scene from a later processing baseline
washed out. A bundle built before 2.1.0 carries neither member, and a reader treats the raster as it
did before. A reader that does not stretch imagery is unaffected.

### 2.0.0 — the open site-context standard: a profile over open formats, placed by every file's frame, in one layout (major; published and frozen)

The first major of the semver era, and the first version written for readers outside Mantle Place. It
removes, moves, renames and narrows members and files, which [compatibility](compatibility.md) §2
defines as a MAJOR, and it is the version from which the 2.x promise (compatibility §8) holds.
[`format-2.md`](format-2.md) §9 to §12 describe it; this entry lists what moved and what a 1.x consumer
does about it. The schema owns the member-level list, and where it and this entry differ the schema
is right. It is served at `2.0.0.json` and is in the freeze ledger.

**What a 2.0 bundle is.**

- **A profile.** MPB defines no file format. Five formats are canonical (COG, GeoPackage, glTF 2.0,
  OpenUSD, IFC 4.0.2.1 (IFC4 ADD2 TC1)) because each has an open specification, royalty-free use and
  two independent implementations; every other file is a courtesy format, shipped but not promised
  ([`format-2.md`](format-2.md) §9).
- **One layout.** Eight top-level folders, an allowlist that is normative for producers, and six
  naming rules ([`format-2.md`](format-2.md) §10). `Metadata/manifest.json` and `README.md` keep their
  names.
- **Frames belong to files.** Every file entry states its own frame, its licence, its sources and its
  `odbl_role` in the neutral part of the manifest (the members 1.14.0 added). A host block becomes a
  set of pointers and pre-computed shortcuts for one host's own plugin; any reader can place every
  file without it.
- **A media type.** `application/vnd.mantleplace.bundle+zip` ([`format-2.md`](format-2.md) §12).

**What moved, for a consumer that read a 1.x bundle.**

- **Folders.** The twelve folders of a 1.x bundle become eight. `Basemap/` and `Vector/` become
  `Features/`, and `Landcover/` becomes `LandCover/`. The files of `Surface/` and `Mesh/` move to
  `Elevation/` and `Site/`, and the 1.x placement text file gives way to the README's Placement
  section. `Records/` is flat and named by the labels the Site Brief uses. The land cover polygons
  are `LandCoverAreas`. **A consumer that located files by pointer needs no change here.** One that
  built a path from a folder name must switch to the pointer values, which is what §3 of
  [`format-2.md`](format-2.md) always required.
- **Names.** Every basename follows the six rules. Different data no longer shares a basename: the
  two 1.x files called `Drape.png`, in two folders, are now two names. The plugin-only copies of 1.x
  (a vector folder inside `Site/`, `TreePointsMetric.csv`, the State Plane drape) are gone; a frame or
  format that a whole class of tools needs is a **variant** with a hyphenated qualifier, such as
  `TreePoints-Engine.csv` or `RoadsDraped-Projected.gpkg`, and a host block points at the shared
  file.
- **The site model and the context.** `Site/Context.usdz` replaces the terrain-only `Mesh/Terrain.usdz`
  and holds the whole site as Produced Work content. `Site/Features.usdz` holds the vector data of the
  same site under the ODbL. Both state their georeference, and store coordinates as offsets from the
  site origin.
- **Formats no longer written for a new order.** FlatGeobuf and the bundle's PMTiles files, which no
  curator tool reads, are gated off, and so is the terrain-only USD, which `Context.usdz` replaces.
  The lon/lat GeoJSON follows once nothing reads it. A consumer that read one of them reads the
  GeoPackage, the glTF or the USD that carries the same content.
- **Licensing is read from the manifest.** The ODbL class of a file comes from its `odbl_role`, never
  from its folder. A missing or unknown role still reads as `database`.
- **Tree points.** One ranked file per frame, with the finest level a row cut of the raw one.
- **The default download** holds only the finest level of each surface and model. The lighter
  levels are still built, kept in the vault and selectable.
- **STAC.** `Metadata/stac-item.json` is new: the bundle as a valid STAC 1.1.0 Item, generated from the
  manifest.

**Members, against 1.15.0.** As the schema states them:

- **Required now.** `file_entries`, and in each entry `frame`, `odbl_role`, `license` and
  `sources`; `location.site_origin`; `layout.stac_item`. A file with no spatial frame (the README,
  the manifest, the STAC Item, a sheet) states `frame: {"placed": false}` and nothing else, and
  `placed` is the one new member of a frame.
- **Removed from `layout`.** `terrain`, `elevation_cog`, `vector`, `placement_txt`,
  `migrated_from`, `basemap` and `imagery` (the PMTiles pointers).
- **Added to `layout`.** `stac_item`, `context_usdz`, `features_usdz`, `landcover_areas_gpkg`,
  `hydrography_gpkg` and `hydrography_dxf`, `linework_dxf`, the four `site_plan_small_*` and
  `site_plan_large_*` sheets, and `projected_variants`, which maps each vector layer to its
  `-Projected` twin. A Site Brief record layer with no key of its own takes `<layer>_gpkg` and
  `<layer>_dxf` under `Records/`.
- **Narrowed.** Every fixed name of the tree is a constant of its `layout` key
  (`layout.dem` is always `Elevation/DEM.tif`), and every archive path, as a pointer or a
  `file_entries` key, is ASCII from `[A-Za-z0-9._-]` with no empty, `.` or `..` segment.
- **Removed from the host blocks.** `hosts.revit.vectors`, the 1.15.0 carrier: 2.0 ships no such
  file, and a projected-CRS reader reads the `-Projected` twins instead. And
  `hosts.unreal.heightmap.uint16_mapping`, which the schema now refuses: a PNG's value mapping
  lives only in its `file_entries` entry (`value_mapping`).
- **Left to the validator.** No two archive paths differ only by case, and a basename never names
  two different things; neither can be a schema pattern.

**Stated when 2.0.0 was published: an untabled GeoPackage row.** A GeoPackage row of
`vector.layers` that lists no `tables` holds exactly one feature table. The producer names it in
PascalCase after the file stem (`RoadSplines`), not after the layer (`road_splines`), and a reader
reads that one table whatever it is called and never the only table of a file that holds several
([`format-2.md`](format-2.md) §6.3). No member changes. The conformance corpus gains
`bundle.v2GpkgSoleTable` and `bundle.v2GpkgSoleTableSeveral`, and `mpb validate` rejects an untabled
row whose file holds more than one feature table (`gpkg.tables-several`) or none
(`gpkg.table-none`).

**What does not change.** The pointer doctrine, the integrity rules, the apply-verbatim rule for
placement values and fail-closed behaviour on a unit or a value set a reader does not know are as
in 1.x.

**Migration, for a reader of 1.x bundles.**

1. Read `version` first, as a JSON type and then a parsed major (compatibility §1). A 2 means the
   layout above.
2. Locate files only through pointer values. A reader that already does so reads both layouts.
3. In a 2.0 bundle every file's frame, licence and `odbl_role` are in its `file_entries` entry. In a
   1.x bundle they are in a host block, in `file_entries` from 1.14.0, or absent.
4. Do not require a courtesy format: read the canonical file for the content, or the pointer that
   exists.
5. A reader of 1.x only, and not updated, refuses a 2.0 bundle (compatibility §3). Bundles already in
   a vault stay at their version and are not repackaged, so a reader that has to read both keeps its
   1.x code path.

**Migration, for a producer of 1.x bundles.** Write the eight folders and nothing else at the root;
name every file by the six rules; write `file_entries` with a frame, a role, a licence and sources
for every file; give a licence as an SPDX expression; ship a STAC Item beside the manifest; and
state version `2.0.0` as a JSON string.

### 1.19.0 — the AutoCAD block's public-record layers and site linework (additive minor; published and frozen 2026-11-05)

Two parts are added to `hosts.autocad`, a MINOR under [compatibility](compatibility.md) §2. Nothing is
removed, re-typed or re-meant, and every host floor at 1.0.0 reads it: a reader that does not read
`hosts.autocad` is unaffected, and one that does and predates these members ignores them as unknown
members. Each host's pin lives in `tools/manifest-conformance/verified-against.json`.
[`format-2.md`](format-2.md) §6.10 explains the members; this entry lists them.

- **`records`**, the public-record layers in the block's `file_frame`, as `records.layers`: each a
  `name` and a pointer to its drawing (`path`, `sha256`, `horizontal_frame`, `horizontal_units`,
  `vertical_units`), its X/Y unit and its heights' unit stated apart. The set is all or nothing.
- **`linework`**, a pointer to the site linework drawing with the same members and no `name`. Present
  only when the drawing is in the block's `file_frame`.
- **`readiness.records`** and **`readiness.linework`**, a §6.1 verdict each; `records` is one verdict
  for the set.

What a reader does differently: a reader of `hosts.autocad` that places these takes both units from
the pointer and not from the drawing, finds the drawings through the block and never through
`layout` or a folder, and treats a part that is not ready as a notice, not a failure. A bundle built
before 1.19.0 carries neither part and no verdict for either, and a reader says the bundle states none
and places the rest.

### 1.18.0 — the AutoCAD host block, for AutoCAD and Civil 3D (additive minor; published and frozen 2026-11-05)

One block is added: `hosts.autocad`, a new `hosts.<hostId>` sub-block, which is a MINOR under
[compatibility](compatibility.md) §2. Nothing is removed, re-typed or re-meant, and every host floor
at 1.0.0 reads it: a reader that does not know the host id ignores the block and infers nothing from
its absence, as for any host id (compatibility §3, [`format-2.md`](format-2.md) §4.2). A reader of a later
`hosts.autocad` reads 1.18.0 blocks as its subset. [`format-2.md`](format-2.md) §6.9 explains the
members; this entry lists them.

- **One host.** The id is `autocad` for AutoCAD and Civil 3D alike. Civil 3D is a part of the host,
  and not a second id, so a plain AutoCAD reader and a Civil 3D reader read the same subtree.
- **`file_frame`**, the frame the block's files share, as for every host block that places files.
- **`contours`**, a second pointer to `Surface/Contours.dxf`, in the shape of `hosts.revit.contours`
  (1.4.0): its horizontal frame, and its X/Y unit and its heights' unit stated apart. Present only
  when the file is in the block's `file_frame`.
- **`surface`**, the terrain source for a Civil 3D surface, with its path, format, hash and frame.
- **`aerial`**, the aerial image with its insertion pre-derived: the lower-left corner, the ground
  size of the whole image and the rotation, in the block's frame, so a plugin inserts the image and
  works nothing out.
- **`readiness`**, a verdict for `contours`, `surface` and `aerial`. The `surface` verdict adds
  `requires`, the host part that can place the file (`civil3d`), so a plain AutoCAD reader can say the
  surface is unavailable there from its own block alone.

What a reader does differently: a reader of `hosts.autocad` takes every value from the block and
derives none, takes the contours' two units from the pointer and not from the drawing, and treats a
`requires` it does not hold or does not recognise as "unavailable in this host". A reader that does
not read `hosts.autocad` is unaffected. A bundle built before 1.18.0 carries no such block, and the
shared pointers it does carry (`elevation.contours`, `imagery.drape`) stay as they were.

### 1.17.0 — a source that timed out at build time, named in a county's coverage gap (additive minor; published and frozen 2026-10-26)

One value is added to the closed set of reasons a holder ships nothing: `timed_out_at_build_time`.
It sits beside `down_at_build_time` in the record-pointer `reason` enum, and `source_id` now names
the source for either. Nothing else in the schema changes beyond the pinned version. A reader that
does not know the value treats it as `no_open_source`, as for any unknown reason.

- **What it means.** A source that covers the holder's part of the extent did not answer in time
  when the bundle was built: Mantle Place's deadline ran out, the source timed out, or it kept
  rate-limiting. The source may be up. `source_id` names it, and the vault regenerates the pointer.
- **What `down_at_build_time` now means.** A source that covers it was marked down, or failed, when
  the bundle was built. Running out of time is no longer filed under it.

What a reader does differently: it handles `timed_out_at_build_time` as it handles
`down_at_build_time`, as a gap that may close on regeneration and not as a county with no open
source, and it reads `source_id` for both. A reader that must show the cause says "did not answer in
time" for the new value and "was down" for the old one. A reader that does neither keeps working
and reads the new value as `no_open_source`.

### 1.16.0 — the road centrelines in the engine's datum, for the Unreal block (additive minor; published and frozen 2026-10-25)

One member is added: `hosts.unreal.road_splines`, a pointer to a GeoPackage of the road centrelines
draped on the engine's ground, so their heights are in the datum the Unreal landscape is in. Every
host floor at 1.0.0 reads it, and a reader that does not know the member ignores it.

- **Why it exists.** From 1.8.0 the shared `road_splines` layer (`vector.layers[]`) is draped on the
  delivered elevation, which on a US order is `NAVD88 (GEOID18)`. The Unreal host's ground is
  `EGM2008-orthometric` and it converts no height, so it placed no roads on a US order. The pointer
  names a file of its own: the same roads, with the same XY, whose Z is in the engine's datum.
- **The members.** `path`, `format` (`gpkg`), `vertical_datum` (`EGM2008-orthometric`, a constant)
  and `z_unit` (`m`) are required. `tables` names the GeoPackage tables to read, `crs` is the Vector
  set's `EPSG:4326`, and `feature_count`, `sha256` and `size_bytes` are the file's own, repeated here
  because a host reads its own block. The attributes are the shared layer's.
- **When it is absent.** The block carries the pointer only where the file shipped. An order outside
  the US has no copy, because its shared layer is already `EGM2008-orthometric`; a US order whose
  engine elevation was not staged has none either, and is never given a NAVD88 file under the pointer.
- **In 2.0.** The same pointer names the `-Engine` frame twin of the road layer,
  `Features/RoadsDraped-Engine.gpkg`; see the 2.0.0 entry for how a twin is named.

What a reader of the pointer does: it reads the Unreal block's copy first and the shared layer after
it, and places a source only where the datum it states is the host's, compared verbatim. It asks the
pointer's `vertical_datum` and never assumes it from the pointer's name, and it converts nothing: the
published difference between the two datums, `elevation.dem.navd88_minus_egm2008_m`, is one number
for the whole site and not a reader's to apply. The shared layer stays as it was, `NAVD88 (GEOID18)`
on a US order, for the hosts that place their ground in the delivery's datum.

The Unreal-scoped corpus case `manifest.unrealRoadSplinesPointer` pins the preference, the refusal of
a copy that states another datum, and the unchanged reading of an order with no copy.

### 1.15.0 — the Revit vectors pointer restated to the shared GeoPackage the bundle ships (additive minor; published and frozen 2026-10-24)

No member is added, removed or re-typed: the schema differs from 1.14.0 only in prose, and in the
`version` stamp. It is a MINOR, and not a patch, because the prose it restates is a contract: it
replaces the description of `hosts.revit.vectors.gpkg` that 1.7.0 wrote and 1.8.0 to 1.14.0 repeated,
which no bundle matched any longer. Every host floor at 1.0.0 reads it. What a reader of the pointer
may now rely on:

- **The file** is one GeoPackage 1.3 at `Site/Vector/SiteVectors.gpkg`, the shared vector file a
  reader MAY take its vectors from instead of the GeoJSON files, which stay beside it.
- **The CRS** is the origin's own, `georeference.origin.projected.epsg`, on every tier including
  `local_ft`. A reader checks the file against that code and refuses a mismatch.
- **The coordinates** are absolute eastings and northings in the origin's `linear_unit` on every
  tier, not offsets. On `local_ft` the GeoJSON files beside it are feet about the origin while this
  file is metric UTM metres, so a reader subtracts the origin in that unit rather than applying the
  GeoJSON offsets.
- **The tables** are named in snake_case for the layer the block lists (`road_splines`,
  `road_polygons`, `water`, `land_use`, `land_cover`, `steep_slope`, `flood_zones`), one per geometry
  family, so no table mixes geometries: a layer's own family keeps the plain name and any other takes
  a family suffix (`water_line`). A `building_footprints` table holds the shared set's footprints,
  which no GeoJSON file carries. Z is carried by `road_splines` only.
- **The columns** an importer reads are `name`, `class`, `subtype`, `fld_zone`, `zone_subty` and
  `lowest_level` (text) and `width_m_estimated` and `threshold_deg` (real). A missing column reads
  as empty and any other column is ignored. A table name a reader does not know is ignored.
- **The hash** is required on the pointer, as on every Revit deliverable, so a pointer without one
  is a producer bug a reader refuses.

Both hosts re-pin to 1.15.0 on two corpus cases that bind the Revit host: `manifest.revitVectorCarrier`
(the carrier is found through its pointer, a layer is the table of its own name verified by the
carrier's hash, and a layer the pointer does not list keeps its GeoJSON file) and
`manifest.reject.revitCarrierHashMissing` (a pointer with no hash is refused, naming the pointer).
Unreal reads no `hosts.revit` block, so no import behaviour changes there.

### 1.14.0 — file frames, the site origin and per-file licensing, in the neutral part of the manifest (additive minor; published and frozen 2026-10-22)

Every item below is additive: no member is removed, re-typed or re-meant, so it is a MINOR under
[compatibility](compatibility.md) §2, and every host floor at 1.0.0 reads it. [`format-2.md`](format-2.md)
§6.8 explains the new members; this entry lists them.

- **`file_entries`**, the optional top-level map from an archive path to what the manifest states
  about that file: its full `frame`, its `odbl_role`, its `license`, its upstream `sources` and, for
  a PNG rendition, its `value_mapping`. Every member of an entry is optional. It is separate from
  the `files` member of 1.10.0, which describes storage on a bundle stored as parts.
- **The File frame** (an entry's `frame`) states, field by field, how to place the file: its
  `horizontal_crs` and `vertical_crs` as separate references, `unit_to_metres` and
  `vertical_unit_to_metres` as numeric factors, `geoid_model`, `axis_order`, `axis_mapping`,
  `coordinate_mode`, `pixel_convention`, `row_order` and `coordinate_epoch`. A producer that writes a
  frame writes it whole. Its value sets fail closed on a member the reader does not know. It is
  distinct from the thin per-host `file_frame` of a host block, which stays throughout 1.x.
- **A CRS reference** names a CRS in exactly one of three forms, a `code`, a `projjson` object or a
  `wkt2` string, chosen per CRS. Horizontal and vertical are separate references, so no file relies
  on a compound EPSG code alone.
- **The site origin**, `location.site_origin`: one point readable by any host, with its latitude,
  longitude, ellipsoidal height and the height in the order's vertical datum, and optionally a
  `geodetic_crs` and a `projected` block (the same point in a projected CRS, with a height and which
  height it is). A glTF or USD file stores its coordinates as offsets from it
  (`coordinate_mode: offset`). A reader applies it verbatim and never re-derives it.
- **The neutral PNG mappings**, an entry's `value_mapping`: how to read a pixel of a PNG rendition
  back as data, for a 16-bit grayscale, a mask, an indexed layer, an RGBA raster and an 8-bit
  passthrough. An `encoding` a reader cannot decode is skipped, never guessed. The host-block copies
  stay throughout 1.x.
- **The three licensing fields**, on an entry: `odbl_role` (`database`, `produced-work` or `none`),
  `license` (an SPDX licence expression) and `sources` (each with a single-id `license`). **A missing
  role reads as `database`**, and so does a role a reader does not know.

Both hosts re-pin to 1.14.0 on four corpus cases: `manifest.fileFramesIgnored` (a full 1.14.0
manifest with a site origin, frames and roles), `manifest.fileEntryNoRole` (a file with no role),
`manifest.fileEntryUnknownRole` (a role value no schema member names) and
`manifest.fileEntryVerticalCrsApart` (a vertical CRS given apart from the horizontal one). Neither
host reads a site origin or a file entry, so no import behaviour changes; each case states what a
reader that does read the new members owes it.

### 1.13.0 — source pointers, for the indexed sources a bundle does not deliver (additive minor; published and frozen 2026-10-21)

Every item below is additive: no member is removed, re-typed or re-meant, so it is a MINOR under
[compatibility](compatibility.md) §2, and every host floor at 1.0.0 reads it.

- **A source pointer** names an indexed source of the source registry that covers the extent where no
  brokered source of its theme does: `source_id`, `publisher`, `theme`, `link` (the publisher's
  landing page), `access_class` and a `reason` of `not_brokered` or `licence_not_cleared`. It carries
  no geometry and no value, and it is never a fallback layer. An unknown reason reads as `not_brokered`.
- **Where pointers appear.** The optional top-level `source_pointers` lists them, at most three per
  theme. `source_pointers_unavailable` is true when the registry could not be read in time; the
  bundle then ships without pointers, and the order never waits on them.
- **A record pointer's `reason`** gains `not_brokered` and `licence_not_cleared`. An unknown reason
  still reads as `no_open_source`.

Both hosts re-pin to 1.13.0 on the corpus case `manifest.sourcePointersIgnored`. Neither host reads a
source pointer; Unreal shows a record pointer whose reason it does not name as `no_open_source`, as
the schema says.

### 1.12.0 — the public-record layers move under `Records/` (additive minor; published and frozen 2026-10-08)

Every item below is additive: no member is removed, re-typed or re-meant, so it is a MINOR under
[compatibility](compatibility.md) §2, and every host floor at 1.0.0 reads it.

- **Where the files are.** A bundle built from 1.12.0 on carries flood zones, parcels and zoning under
  one `Records/` folder: `Records/Flood/FloodZones.gpkg`, `Records/Parcels/Parcels.{gpkg,dxf}` and
  `Records/Zoning/Zoning.{gpkg,dxf}`. A bundle built earlier keeps `Flood/`, `Parcels/` and `Zoning/`
  at its root. No key is renamed: only the values of `layout.flood_zones` and of each layer entry's
  `path` change, and the schema now declares the layout keys `parcels_gpkg`, `parcels_dxf`,
  `zoning_gpkg` and `zoning_dxf`, which 1.11.0 left to the open-members rule.
- **A reader locates a file through its manifest path and never by folder.** One that hard-codes
  `Flood/`, `Parcels/` or `Zoning/` is wrong for both layouts.

Both hosts re-pin to 1.12.0 on the corpus case `manifest.recordsFolderIgnored`. Neither host reads a
parcel or zoning layer, and both locate flood zones through the manifest.

### 1.11.0 — record pointers, for the public records a bundle does not deliver (additive minor; published and frozen 2026-10-08)

Every item below is additive: no member is removed, re-typed or re-meant, so it is a MINOR under
[compatibility](compatibility.md) §2, and every host floor at 1.0.0 reads it.

- **A record pointer** says who holds a public record this bundle does not deliver for part of its
  extent, where the holder publishes it, and why nothing ships from it: `record_holder`,
  `jurisdiction`, `state`, `link` (null where none is known) and a `reason` of `no_open_source`,
  `terms_restrict_commercial_use` or `down_at_build_time`, with `basis`, `screened_on` and
  `source_id` where they apply. It names a holder, never a parcel or a district; it carries no
  geometry and no value, and it is never a fallback layer. An unknown reason reads as `no_open_source`.
- **Where pointers appear.** The optional `parcels` and `zoning` layer families, now declared, gain
  `record_pointers`, present even where no file of the layer shipped, and `completeness.record_pointers`
  lists every pointer of the bundle with its `layer`. A pointer never changes `completeness.state`.
- **`completeness.skipped_sources`**, now declared: each public-record source that covers the extent
  and delivered nothing (`layer`, `source_id`, `record_holder` and a `reason` of `source_down`,
  `source_failed` or `source_timeout`). It leaves the bundle partial; the same source also stands as
  a `down_at_build_time` pointer.

Both hosts re-pin to 1.11.0 on the corpus case `manifest.recordPointersIgnored`. Neither host reads a
record pointer.

### 1.10.0 — a bundle stored as parts, and the archive that holds some of them (additive minor; published and frozen 2026-10-03)

Every item below is additive: no member is removed, re-typed or re-meant, so it is a MINOR under
[compatibility](compatibility.md) §2, and every host floor at 1.0.0 reads it. A bundle stored as one
zip carries neither new block and reads exactly as before.

- **`files`**, on a complete bundle stored as parts: every file of the whole bundle by archive path,
  in archive order, each with the `part` that holds it, its `size_bytes` and the `sha256` of its
  exact bytes. It describes the whole bundle in every archive cut from it, so every such archive
  carries the same manifest; in a partial archive it lists only the parts landed so far. The
  manifest itself is never listed. Absent, the archive is verified whole by the sidecar's
  `bundle.sha256`, as before.
- **`view`**: what this one archive holds. `kind` is `everything` (every part at every level, the
  sealed archive the sidecar describes), `selection` (a curator's download selection) or `host` (a
  host plugin's own request); an unknown kind means the archive holds exactly `parts`. `partial`
  says the archive was cut before the bundle completed, `snapshot` the bundle version it was cut
  from, `parts` the parts it holds, `missing` the parts it was asked for that had not landed, and
  `file_count` its member count, this manifest included. A pointer to a file whose part is not in
  `parts` names a file this archive does not hold. A host that does not declare view support never
  receives a partial archive.
- **A part** is a packaging token at a fidelity level, `<token>@<level>`, or one of a few parts that
  belong to no token (`readme`, `placement_txt`, `site_brief`, `revit_vectors`, `other`). A reader
  compares a part id and never parses it beyond the `@`.
- **Level pointers declare what 1.9.0 bundles already carried**: a level file's `format`, the
  `formats` of a terrain mesh level with their companions, `texture`, vertex and triangle counts,
  `footprint_count` and `triangle_budget`, a heightmap level's resolution, post spacing, pixel-to-height
  mapping and Landscape transform, a grid level's size, ground sample distance and extent, a mesh
  level's frame, datum and axes, and a deviation's `posts`. MAX may state the entry's own sizes.

Both hosts re-pin to 1.10.0 on the corpus case `manifest.bundlePartsIgnored`. Neither host reads a
view yet: each reads the bundle it is given as it read a single zip.

### 1.9.0 — fidelity levels, and trees in rank order (additive minor; published and frozen 2026-10-02)

Every item below is additive: no member is removed, re-typed or re-meant, so it is a MINOR under
[compatibility](compatibility.md) §2, and every host floor at 1.0.0 reads it.

- **`levels`, four fidelity levels per deliverable.** `RAW` is the source-native data with nothing
  capped or reduced; `MAX` is the entry itself, its key and meaning unchanged, and what every bundle
  before 1.9.0 delivered; `MED` and `MIN` are less of it, or coarser, from the same source data. All
  four are always named. MAX names no file of its own and may carry a `cost_driver`, the published
  count a level's import cost scales with in a host (`elements`, `cuts`, `triangles`, `pixels` or
  `posts`). Every other level is exactly one of three shapes: a **pointer** to a file of its own,
  stating its own frame and datum with the entry's keys and, for a coarsened surface, its measured
  `deviation` against the DEM; a **`cut`** of the MAX file, either its first `rows` (a ranked row
  file) or the features whose `lowest_level_field` names that level or a lighter one, an unknown
  form failing closed to an unavailable level; or **`same_as`** another level, with a `reason`.
  `levels` is declared on the elevation, imagery, basemap, mesh, buildings, Cesium terrain, Site
  Brief and tree-point entries, on a shared vector layer, on the derived raster pointers, and on
  every file pointer in both host blocks. Absent, an entry reads as MAX only. A host reads the levels
  in its own block and picks one; it never derives a level.
- **Trees in rank order.** `landcover.tree_points` and `hosts.unreal.foliage_points` gain `rank`, the
  rule the rows are ordered by, with its `version` and `thinning_radius_m`, `point_cap`, the most
  crowns the MAX file holds, and `uncapped_point_count`, every crown detected. A row's number is its
  rank at every level: MAX is ranks 1 to the cap, MED and MIN are row prefixes, and RAW holds every
  crown in the same order. The rank thins dense canopy first, so a capped forest stays even rather
  than keeping its tallest trees. A bundle built since the rank no longer carries
  `truncated_to_tallest`, which keeps its meaning on the bundles that do.

The hosts' re-pin to 1.10.0 covers 1.9.0 with the corpus case `manifest.fidelityLevelsIgnored`.
Neither host offers a level yet: each imports MAX, the entry it always read.

### 1.8.0 — the datum of every height, and US terrain from USGS 3DEP (additive minor; published and frozen 2026-10-01)

Every item below is additive: no member is removed, re-typed or re-meant, and the one shape that
changes, a source's acquisition date, is loosened to admit the month-precise dates producers state.
1.7.0's `format: date` there was an annotation, not a constraint. So it is a MINOR under
[compatibility](compatibility.md) §2, and every host floor at 1.0.0 reads it. What changes on a US
order is content, not a key: the DEM comes straight from USGS 3DEP wherever a 3DEP rung covers the
AOI, so the ground is bare earth, and the heights in the delivery CRS move to the datum surveyors
there work in. From 1.8.0 every such height says which datum it is in.

- **A height names its datum, and there are two.** Every height in a bundle is an orthometric height
  in `EGM2008-orthometric` or in `NAVD88 (GEOID18)`. A datum a reader does not know fails closed: the
  height's datum is undetermined, and it is never converted. On a US order, an AOI inside the
  GEOID18 grid of the contiguous United States, the files in the delivery CRS are NAVD88: the DEM,
  its contours, the LandXML, toposurface-point and DXF surfaces, the IFC site model, the road
  splines' heights, the Revit block and the tree points. The content made for an engine stays
  EGM2008 on every order: the heightmap, the terrain and buildings meshes, the Cesium terrain and the
  whole Unreal block. Every other order is EGM2008 throughout, as every bundle before 1.8.0 was.
- **Where each datum is stated.** `vertical_datum` is declared on `elevation.dem`,
  `elevation.contours`, `elevation.landxml`, `elevation.points_csv`, `elevation.surface_dxf`,
  `buildings.ifc`, `mesh` (beside `vertex_z_datum`), `landcover.tree_points`, and a shared vector
  layer whose geometry carries heights, which today is `road_splines`. `hosts.unreal.foliage_points`
  states it too, always EGM2008: on a US order its pointer names `Landcover/TreePointsMetric.csv`, the
  same trees on the engine's ground, metric orders included. `elevation.hillshade` and the derived
  raster pointers state `derived_from_datum`. `hosts.revit.georeference.vertical_datum` and
  `hosts.revit.contours.vertical_datum` stay free strings, now documented with the same two values.
- **`elevation.dem.navd88_minus_egm2008_m`**, on a US order only: NAVD88 minus EGM2008 at the AOI's
  centre, in metres. It is one number for the site, for a person to read; the engine content was
  shifted point by point, not by it.
- **`elevation.dem` says where it came from.** `provenance` names the provider, `source_tier` the
  tier that shipped, and on a US order `ladder` lists each USGS 3DEP rung tried, 1 m, then 1/9
  arc-second, then 1/3 arc-second, with what became of it, and `failover` says why the DEM came from
  elsewhere when no rung shipped. `effective_gsd_m` and `resolution_confidence`, emitted for some
  time, are declared, and `resolution_confidence` gains `conservative_smooth_terrain` for a 3DEP DEM
  whose smooth ground measures coarser than it is. A source's `acquired` dates may be `YYYY-MM` where
  its producer states only the month; no day is invented.
- **A DEM straight from 3DEP is bare earth.** Its `surface_model` is `dtm`, always, so a US order
  whose DEM comes from a 3DEP rung delivers ground without canopy or structures. That is a change of
  content under an existing key.
- **3DEP is named where it is credited.** `attribution.sources[].provider_id` documents `usgs-3dep`
  for a DEM taken straight from 3DEP, and Mapterhorn is credited only when it shipped. A DEM source's
  `id` names a 3DEP rung the way Mapterhorn's index does: `usgs-3dep-1m`, `usgs3dep19`, `usgs3dep13`.

⚠️ **Additive in the schema is not additive in every reader**, the second time a minor has needed
saying so. The Unreal host's ground is EGM2008, and it places the shared `road_splines` with the
heights the file carries. From 1.8.0 those heights are NAVD88 on a US order, so the Unreal reader as
released through `unreal-0.5.0` places a US order's roads above or below its landscape by up to a
metre, and the import reports success. The reader that pins 1.8.0 reads the layer's `vertical_datum`
and places the layer only where it is `EGM2008-orthometric`, compared verbatim; it refuses any other
datum by name, and on a layer from 1.8.0 on an unstated one too, and converts nothing. No copy
of the road layer in the engine's datum was published through 1.15.0, so on a US order of that
period the Unreal host places no roads; 1.16.0 publishes one (`hosts.unreal.road_splines`). The Revit
host places its block in the delivery's datum, and the shared road layer is in that same datum, so it
reads nothing it must refuse.

Both hosts re-pin to 1.8.0 on the corpus case `manifest.verticalDatumsIgnored`, a US order carrying
every new member; the Unreal-scoped `manifest.roadSplinesStatedDatum` pins the road-layer refusal.

### 1.7.0 — an honest delivery verdict, and the unit of every value (minor, with one exception to compatibility §2; published and frozen 2026-09-30)

Every item below but one is additive, and no member is removed or re-typed, so every host floor at
1.0.0 reads it. The new requirements bind a producer writing 1.7.0, not a reader.

**The one exception is an exception to [compatibility](compatibility.md) §2**, which says a field is
never reused with a changed meaning: `attribution.order_id` held the packaging job's id before 1.7.0
and holds the order from 1.7.0 on. No earlier schema declared the key, so nothing that validates
against a schema breaks, but the version number cannot warn a reader that took the key for either
meaning. What a reader must do is the item below: read `attribution.order_id` as the order only
where `attribution.job_id` stands beside it.

- **`completeness` states its verdict in one word.** `state` is `incomplete` when a must-ship
  artifact is missing, `partial` when every must-ship artifact shipped but a token the build set
  out to produce did not, and `complete` otherwise; `failed` names the lost tokens, and a producer
  writing the block writes both. `delivered_checked` and `delivered_missing` record the check of
  every delivered claim against the zip's own members: a claim the check refutes leaves
  `packaging.delivered` and is counted a failure. A token the build never attempted is still an
  offer rather than a failure — and from 1.7.0 the first build of a base-on-demand bundle attempts
  `flood.nfhl_gpkg`, so a flood GeoPackage missing there is a failure.
- **`attribution` names the job and the order apart — the exception to §2.** `attribution.job_id`
  is new: the packaging job that wrote the bundle. `attribution.order_id` is declared for the first
  time, as the curator's order — the top-level `order_id` again, or null when the packaging run did
  not know it. Before 1.7.0 the same key was emitted undeclared and carried the *job* id. So a
  reader must take `attribution.order_id` as the order only when `attribution.job_id` is present
  beside it; without `job_id` the key is a job id, which changes on every rebuild and joins no
  order, and a null is no order either. The top-level `order_id` means the order wherever it
  appears, in every version.
- **`elevation.dem` names its sources.** `sources` is new and optional: the upstream elevation
  source or sources the DEM was built from, each with its native resolution and surface model and,
  where its producer states them, its acquisition dates, method, quality levels and stated vertical
  accuracy. `surface_model` gains `dtm`, bare earth; a reader already treats a value it does not
  know as `unspecified`.
- **`elevation.contours` says why its interval is what it is.** `interval_m`, already emitted, is
  declared; `major_interval_m`, and `major_interval_ft` on a feet-valued DEM, give the index-contour
  interval; and `interval_rule` records which of three floors — the relief, the sources' stated
  accuracy, or the measured detail — set the interval, with each floor's inputs, and a floor whose
  input is unknown as null.
- **A value states its unit apart from its grid.** `value_units` is new on `elevation.hillshade`
  (always `none`) and on every derived raster pointer — `deg` for slope and aspect, `m` for canopy
  height on every order, `none` for a ratio, a mask, a class code or a weight — because a grid's
  `units` had been read as its values'. A shared vector layer may state `field_units`, the unit of
  each measured attribute it carries.
- **A mixed-geometry vector layer may be split by geometry family.** In the shared `vector` set, a
  layer that mixes points, lines and polygons can ship one file per family, each format row naming
  its `geometry_family`, or one GeoPackage whose row names a table per family in `tables`. One layer
  can then carry several rows of one format, and a consumer reads all of them, taking the file of
  each family it uses ([format](format-2.md) §6.3).
- **`hosts.revit.vectors.gpkg`** is new: the Revit host's vector layers again, in the same frame,
  as one GeoPackage whose CRS is part of the file, for GIS and CAD tools. It sits beside `layers`,
  and the Revit host reads the GeoJSON files, never this.

### 1.6.0 — the Site Brief, and what the DEM's surface is (additive minor; published and frozen 2026-09-26)

Every item below is additive, and nothing is removed or re-meant, so it is a MINOR under
[compatibility](compatibility.md) §2 and every host floor at 1.0.0 reads it.

- **`site_brief`** is new and optional: a pointer to the Site Brief, `Brief/SiteBrief.pdf`, a PDF
  about the site made from the order's own data, with its digest and size. It is built once, with
  the order's first bundle, and carried forward unchanged by a rebuild. Its absence is not a defect
  of the bundle: an order built before the brief existed carries none, and the brief never blocks
  an order.
- **`elevation.dem` declares two members it was already emitting.** `surface_model` says what the
  delivered DEM's surface is — `dsm` only where it is known to be a surface model, canopy and
  structures included, and `unspecified` wherever the source does not say; a reader treats an
  unknown value as `unspecified`. `void_fraction_in_aoi` is the share of the ordered area the DEM
  had no data for, from 0 to 1; above 0, the surfaces derived from the DEM carry filled values
  there.

### 1.5.0 — the Stylized map's picked files (additive minor; published and frozen 2026-09-26)

Every item below is additive, and nothing is removed or re-meant, so it is a MINOR under
[compatibility](compatibility.md) §2 and every host floor at 1.0.0 reads it.

- **`basemap` names what painted it**: `flavor`, the map style that painted its tiles, and
  `basemap_vintage`, the date of the map data it was painted from. A bundle made before 1.5.0 names
  no flavor, and none is inferred. `flavor` is an open vocabulary: styles are added over time, and
  a reader never refuses one it does not know.
- **`basemap.cog`** is new and optional, present only when the curator picked it: the Stylized map
  as an RGB GeoTIFF, `Basemap/Basemap.tif`, with no labels and no relief, on the same grid, CRS and
  extent as the delivered imagery GeoTIFF, so the two overlay exactly.
- **`basemap.drape`** is new and optional, present only when the curator picked it: the Stylized
  map as a PNG drape, `Basemap/Drape.png`, baked in the same **fixed** frame as `imagery.drape` and
  under the same size cap. The same frame rule applies: a host whose origin is not the drape's
  `extent_crs` does not drape it ([format](format-2.md) §6.4).
- **`layout.basemap_cog`** and **`layout.basemap_drape`** point at the two files, each present only
  when its file is.

### 1.4.0 — steep ground, flood provenance, and Revit's own contours (additive minor; published and frozen 2026-09-24)

Every item below is additive, and nothing is removed or re-meant, so it is a MINOR under
[compatibility](compatibility.md) §2 and every host floor at 1.0.0 reads it. The new
requirements bind a producer writing 1.4.0, not a reader.

- **`elevation.steep_slope` is declared.** Through 1.3.0 the block was emitted without a schema
  entry, with a path, a threshold and a feature count only. It is now a pointer to the steep-ground
  polygons, `Elevation/SteepSlope.gpkg`: every region of the delivered DEM at or above a slope the
  platform states, in the delivered DEM's own grid rather than degrees, with that grid, its unit and
  the threshold stated beside the path. The threshold is the platform's policy, carried on every
  feature too; a reader shows it as published and never derives steep ground from the slope
  raster. A flat area of interest ships no file and no pointer.
- **`flood.nfhl` names the maps its zones came from**: the flood-study ids the delivered zones were
  published in, and, when the panel query answered, the map panels over the area with their
  effective dates — the authoritative maps a zone is to be checked against. The regulatory caveat
  stands: a zone in the bundle is context, never a determination.
- **`hosts.revit.contours`** is new: a second pointer to the published contours,
  `Surface/Contours.dxf`, present only when the file states its own frame and that frame is the
  block's `file_frame`, with its horizontal and vertical units stated apart because the file has one
  unit for the whole drawing. A bundle whose contours predate 1.4.0 carries no pointer.
- **`hosts.revit.vectors` may carry two more layers**, `steep_slope` and `flood_zones`: this host's
  copies of the steep ground and the flood zones in its own frame, each feature carrying its
  published attributes verbatim.
- **`hosts.revit.readiness` gains `steep_slope`, `flood_zones` and `contours`**, and a 1.4.0 block
  states all three: whether each shipped, and if not, why. An absent flood layer is not a statement
  that the site has no flood hazard.

### 1.3.0 — files state their frame, and a host is handed its own (additive minor; published and frozen 2026-09-23)

One minor carries the whole change: every item below is additive, and nothing is removed or
re-meant, so it is a MINOR under [compatibility](compatibility.md) §2 and every host floor at 1.0.0
reads it.

- **`hosts.revit.drape`** is new and optional: the satellite imagery drape in the Revit origin's
  frame, with its `extent`, `extent_crs`, `units`, pixel `width` and `height`, and `sha256`. On a
  State Plane delivery it names a drape baked from the delivered State Plane imagery,
  `Imagery/Drape.StatePlane.png`; where the delivery grid is already the metric UTM grid it names
  `Imagery/Drape.png`. Why a drape is carried per frame is [format](format-2.md) §6.4.
- **`imagery.drape` is unchanged in shape and is now described as what it always was**: the
  fixed-frame drape, on the AOI's metric UTM grid on every delivery. Before 1.3.0 a State Plane
  bundle carried no drape on its delivery grid at all, so a Revit reader that placed
  `imagery.drape` against a State Plane origin had nothing correct to place.
- **`hosts.<hostId>.file_frame`** is new on `hosts.unreal` and `hosts.revit`, beside the
  `georeference` it is read with: the CRS and the horizontal and vertical units every file the block
  points at shares, as a projected or a local frame ([format](format-2.md) §4.2). Unreal's is the
  AOI's metric UTM zone on every delivery; Revit's follows the delivery.
- **`hosts.revit.vectors`** is new: the vector layers the Revit host places, as GeoJSON in its own
  frame on every delivery, so a State Plane delivery no longer leaves Revit with only a geographic
  set it may not project ([format](format-2.md) §6.5). `hosts.revit.readiness` gains `vectors`.
- **`vector.crs`** is new: `EPSG:4326`, stating the frame the shared set has always been in.
- **`landcover.tree_points` and `hosts.unreal.foliage_points` each state their file's frame** —
  `crs`, `units` (the `ground_z` column) and `horizontal_units` (`x`, `y`) — and REQUIRE it. The
  Unreal pointer's units are `m` by schema, and on a foot delivery it names a new file,
  `Landcover/TreePointsMetric.csv`, the same trees restated in the metric UTM grid; on a metric
  delivery it still names `Landcover/TreePoints.csv`. Before 1.3.0 it named the delivered file on
  every delivery, so on a State Plane delivery a reader subtracting its metric origin put every tree
  a thousand kilometres off site. A foot delivery built before 1.3.0 carries no `foliage_points`
  until its next rebuild. No column is renamed ([format](format-2.md) §6.6).
- **`delivery.label`** is new and optional: the display words for the delivery CRS — the EPSG
  registry name of the projected zone, or a fixed phrase on a local grid — the same words the
  platform shows a person. Every earlier bundle lacks it; there, the same words follow from `tier`
  and `horizontal_epsg`, which have described the delivery frame since the block arrived.

### 1.2.0 — the foliage type (additive minor; published and frozen 2026-09-19)

The tree-points CSV gains a sixth column, `foliage_type`, and `landcover.tree_points` gains an
optional `foliage_type_vocabulary` naming the closed vocabulary its values are drawn from — `"1"`,
which is `tree` and `shrub`, read from the ESA WorldCover class under each point. The rules a reader
follows are [format](format-2.md) §4.4. `hosts.unreal.foliage_points.columns` now states the columns
the CSV actually carries rather than a fixed list of five.

Nothing is removed or re-meant, so this is a MINOR under [compatibility](compatibility.md) §2 and
every host floor at 1.0.0 reads it. Both hosts re-pin to 1.2.0 with the column exercised: Unreal's
tree-points reader resolves columns by header name, and Revit's reader already did. The pins move
from 1.1.0, which both hosts took on 2026-09-19.

⚠️ **Additive in the schema is not additive in every reader.** Unreal's tree-points reader as
released through `unreal-0.4.0` matched the header as one exact string and counted five fields, so
the new column would have dropped the whole tree layer on import, with the import still reporting
success. The platform emits the column only once a tagged Unreal release carries the fixed
reader — `unreal-0.5.0`, tagged the same day — the order 1.0.0 was shipped in, for the same reason.
[Format](format-2.md) §4.4 now states the rule that reader broke.

### 1.1.0 — the location block and its time zone (additive minor; published and frozen 2026-09-19)

A new **required** top-level block, `location`, holds facts about the place that are the same for
every host. Unlike `hosts.<hostId>`, which a host reads only its own of, every host may read it
([format](format-2.md) §4.1). Its first member is `location.time_zone`:

| Field                   | Meaning                                                                                   |
| ----------------------- | ----------------------------------------------------------------------------------------- |
| `iana`                  | IANA zone name, e.g. `America/Denver`. The authority for a host with tzdata.              |
| `utc_offset_standard_h` | Standard-time offset in hours; the smallest offset in the build year. Fractional, unclamped. |
| `observes_dst`          | Whether the clocks show more than one offset in the build year.                           |
| `tzdata_version`        | The IANA tzdata release the offsets came from. Provenance only.                           |

**Why it is not under `hosts.revit`.** The Revit plugin asked for it there so that `SiteLocation`
could be completed without deriving a zone from longitude. But Unreal's SunSky takes a time zone
too, and neither host takes a zone name: both take a standard offset and a separate daylight-saving
switch. So the numbers are pre-computed once, beside the name, and published where every host can
read them.

**Where it is resolved.** At the AOI-bbox centroid, the point `delivery` already resolves from, for
the year of `updated_at`. The boundaries cover the whole globe, open ocean included (`Etc/GMT±N`), so
the block is always present on a 1.1.0 manifest.

**Attribution.** The zone is looked up in timezone-boundary-builder's boundaries, which are ODbL.
Every bundle credits them in `attribution.sources`.

**Required, and still a minor.** Each published schema pins `version.const` to exactly one version,
so "required" binds only a producer writing a 1.1.0 manifest; no 1.0.x document is ever validated
against it. To a consumer the block is additive, which is what [compatibility](compatibility.md) §2
asks of a minor. "Narrowed" there means narrowing an existing field, and nothing existing changed.

**What a host must do.** Nothing, to keep importing: a 1.0.x reader ignores the unknown block, per
[compatibility](compatibility.md) §3. A host that wants the sun right reads `location.time_zone`.
Each host re-pins `verified-against.json` to 1.1.0 once its reader has been exercised against it.
Both registered hosts did so on 2026-09-19, on the corpus case `manifest.locationBlockIgnored`, which
binds a reader to accepting the block it does not consume.

### Within 1.0.1 — the vector layer vocabulary, stated (2026-09-18)

No schema version was published, and nothing a reader parses changed. The seven names a
`vector.layers` entry can carry, and what a layer's presence or absence means, are now written down
in [format §6.3](format-2.md#63-vector-layers-by-name). The corpus gained
`manifest.vectorLayerVocabulary`, which names every layer, and `manifest.vectorLayerUnknownName`,
which a reader must accept while ignoring the name it does not know.

The vocabulary lives in the prose and the corpus, not in the schema. The schema has always typed a
layer's `name` as a free string. Closing it with an enum would narrow what validates, and under
[compatibility](compatibility.md) §2 a narrowing is a MAJOR change. It would also turn every future
layer into another release.

One producer behaviour changed to make the absence rule true. A layer used to be skipped silently
when reading or writing it failed, while the rest of the set shipped, so a failure looked like an
empty area. Now any failed base layer withholds the whole set, and the packaging block reports it
as a failure. That changed only when a set ships, not its shape, so this is not a version.

### 1.0.1 — the editorial patch (published and frozen 2026-08-24)

Nothing a reader parses changed. 1.0.0 was published *ahead* of the producer cutover, so its
`description` opened with a banner saying the version was not yet published and that v19 remained
canonical — true on the morning it was frozen, false by that afternoon. Freeze-on-publish has no
exception for prose, so the only way to correct a published description is to supersede it, and
§2 of [compatibility](compatibility.md) says an editorial change is a PATCH.

1.0.1 is that patch: the same shape, with the banner retired.

**"Editorial" is proved, not asserted.** The two documents differ at exactly seven JSON paths —
`/$id`, `/title`, `/description`, `/properties/version/const`,
`/properties/version/description`, `/examples[0]/version`, `/examples[1]/version` — and are equal
once those are normalised away. `check_manifest_conformance.py` performs that
recursive strip-and-compare itself, so a release mislabelled as a patch fails the gate.

**What a host must do: nothing.** Both plugins compare against a floor, so a 1.0.1 bundle imports
on the shipped v0.2.0 with no re-pin and no release. That is the PATCH obligation in
[compatibility](compatibility.md) §2 working as specified.

⚠️ **What it did cost.** `version.const` couples the schema document to the value every bundle
stamps, so an editorial patch restamps production output and obliges one more ETL Suite promote.
A patch is free for *consumers*; it is not free for the producer.

The conformance corpus stays pinned at 1.0.0 deliberately — nothing links the corpus pin to a host
pin, and `validity-truth-table.json`'s `minSupportedManifestVersion` is asserted with exact
equality against both host floors.

### 1.0.0 — the Mantle Place Bundle re-baseline (published and frozen 2026-08-22)

One clean break ends the integer era. No artifact, no pointer value and no unit changed: the
restructure is entirely key names, key locations, and honesty about fields that were already being
emitted.

- **`version` becomes the semver string `"1.0.0"`**, replacing the integer `19`. Consumers
  distinguish the two families by JSON type and compare the semver major.
- **snake_case everywhere.** The surviving camelCase keys were renamed — the top-level job and
  timestamp keys, the quantized-mesh block and its members, its licensing entry, five `layout` keys,
  and the sidecar block's size field.
- **`hosts.<hostId>` generalisation.** The per-host top-level blocks moved under one `hosts`
  envelope, and the separate readiness block folded in as `hosts.<hostId>.readiness`. A host plugin
  now reads exactly one subtree. This is the shape every future host inherits; adding one is a minor
  release.
- **The legacy PMTiles-era `terrain` block was retired**, with no replacement. Historical artifacts
  in re-packaged bundles stay discoverable through the declared legacy `layout` pointers, which keep
  their earlier "emitted only when the artifact exists" semantics.
- **Fields that were emitted but undeclared became declared**: the delivery-completeness verdict,
  the order identity, and the sidecar-only `bundle` block.
- **Platform-private runtime thresholds were evicted** into a non-normative `platform` block,
  explicitly outside the interchange contract.
- **Policy**: freeze-on-publish replaced freeze-on-supersede, and the compatibility policy became
  spec-facing and explicit. See [`compatibility.md`](compatibility.md).

> **On this schema's own `description`.** 1.0.0 was published and frozen *ahead* of the producer
> cutover, so that host plugins could pin the next contract over the network before any bundle
> carried it. Its `description` therefore opens with a banner saying the version is not yet
> published and that v19 remains canonical — true on the morning it was frozen, false by that
> afternoon, when the producer and the web consumers cut over. Freeze-on-publish is one-way and has
> no exception for prose, so the banner stays exactly where it is: the bytes a reader hashes against
> [`frozen.lock.json`](https://mantle.place/.well-known/schemas/bundle-manifest/frozen.lock.json)
> are the bytes that were published. **1.0.0 is the canonical contract as of 2026-08-22**, banner
> notwithstanding; every constraint in the document is correct and current. It was superseded by
> the editorial [1.0.1](#101--the-editorial-patch-published-and-frozen-2026-08-24) on 2026-08-24;
> 1.0.0's bytes, banner included, stay published and frozen as the record of that publish moment.

---

## Integer era — Public pre-history

Every version below is frozen and still served. Versions 1–6 predate the published-schema era; no
schema was ever published for them, and their only record is the producer's own source history. The
published pre-history begins at v7.

### v19 — the Revit host block, and one closed reason vocabulary (2026-08-10)

- New optional top-level `revit` host block: pre-derived placement the plugin applies verbatim — a
  georeference in the delivery CRS, with identity grid rotation by construction and an origin
  carrying its own linear unit — plus per-artifact toposurface-points, surface-DXF and IFC-site
  entries with fail-closed digests. Deliberately **not** shaped like the Unreal georeference, which
  stays metric UTM unconditionally.
- The `revit` block's origin is addressed to the Revit host by name (`revit.georeference.origin.projected`), so a reader no longer needs `delivery.local_origin`, which
  only the `local_ft` tier emitted; a reader prefers the `revit` origin and falls back to `delivery.local_origin`. The origin's
  `linear_unit` is its own, not the artifacts', and `grid_rotation_deg` is read, not assumed zero.
- BREAKING (restriction): the absence-reason field, in both the packaging block and the readiness
  block, became a closed enum drawn from one shared vocabulary — which required growing that
  vocabulary to cover every case it now had to close.
- Two additive edits landed after publication, legal under the freeze-on-supersede rule then in
  force: optional digest and point-count fields on the foliage-points entry, and the declaration of
  the imagery drape and a DEM bounds field.

### v18 — per-host readiness, and declaring what was already emitted (2026-08-09)

- BREAKING: the readiness block was normalised per host — `<host>.<import_path>` carrying presence
  and a reason — and the anonymous engine-specific keys moved under their host, beside the Revit
  sub-block that had been shipping undeclared. A reason is now carried on every absent path of every
  host.
- Everything the producer already emitted became schema-declared: the Unreal landscape-layer and
  foliage-point blocks, the Revit layout pointers, and the landcover and flood blocks with their
  pointers.
- An additive edit landed two hours after publication. That event is what exposed the freeze gap and
  produced the freeze ledger — and, eventually, freeze-on-publish.

### v17 — DCC-agnostic layout (2026-07-17)

- Pointer **values** moved to the tool-free zip layout: the engine- and tool-named folders folded
  into the modality vocabulary. Manifest **key names** were unchanged, and the pointer-driven
  importer needed zero code change — the clearest demonstration of why
  [the pointer doctrine](format-2.md#3-the-pointer-doctrine) exists.
- Additive: a top-level updated-at timestamp, re-stamped on each rebuild while the created-at
  timestamp began preserving the original build time; and a layout key recording lazy-migration
  provenance for older archives rebuilt on their next vault pick.

### v16 — imperial raster completion and the US coverage ladder (2026-07-16)

- On an effective-imperial order the delivered rasters convert too: the DEM *is* the feet DEM on the
  State Plane foot grid, imagery warps to the zone, and hillshade and contours derive from the feet
  DEM at round-foot intervals.
- One bump declared the whole coverage-ladder vocabulary up front: a new top-level `delivery` block
  naming the unit system, the tier, the horizontal EPSG, the linear unit and — where no projected
  foot zone exists — a local origin. Per-artifact units extended to raster entries, alongside a
  separate horizontal-units field. Ground sample distance stays honest metres always.

### v15 — delivery units (2026-07-16)

- Additive top-level unit system, and per-artifact units on the CAD/BIM entries. Engine geometry and
  georeferenced rasters stayed metres in this version; the rasters converted in v16.

### v14 — vault pick-and-process packaging semantics (2026-07-11)

- Honest packaging for a marker bundle whose artifacts have not been materialised yet: a delivery
  model, the fixed base set the initial job always produces, a packaging source value naming the
  on-demand path, and an absence reason meaning "available on request". On a marker bundle the
  selected set is overloaded to the full entitlement, while delivered and not-delivered carry the
  per-archive truth.

### v13 — layout renames and honest manifest semantics (2026-07-10)

- In-zip layout renames; keys unchanged, only pointer values moved.
- New top-level quantized-mesh block, making the tileset a first-class deliverable and reducing the
  older `terrain` block to legacy PMTiles only. The two legacy layout pointers became
  emitted-only-when-the-artifact-exists.
- A deliverable class marking bundles that carry an ODbL vector set alongside produced-work layers,
  plus the per-family `licensing` block that says which is which.

### v12 — packaging-format selection (2026-07-02)

- New required `packaging` block recording the resolved format selection, from which the
  completeness contract derives its expected set. Later format additions joined additively, without
  a bump.

### v11 — the ODbL vector-export set (2026-06-28)

- Optional `vector` block: vectors shipped **as** a licensed Derivative Database under ODbL
  pass-through, with per-layer file, format and digest entries.

### v10 — building massing (2026-06-27)

- Optional `buildings` block: extruded footprints baked as a Produced Work mesh, with footprint and
  triangle counts, height-source disclosure, format entries, and a layout pointer.

### v9 — unconditional maximum-resolution elevation (2026-06-26)

- A dead feature-flag was removed and coverage-aware maximum-resolution elevation became
  unconditional, with the resolved resolution recorded honestly. Added the per-zone mosaic
  breakdown.

### v8 — pipeline provenance (2026-06-22)

- Additive, always-present `pipeline` block, so that every bundle self-reports which code produced
  it and two bundles of the same AOI are distinguishable. Unresolved values use an explicit
  "unknown" sentinel rather than being omitted.

### v7 — the Unreal Engine import path (2026-06-17)

- Additive top-level `unreal` block: the 16-bit Landscape heightmap entry with its exact transform
  math, a flat projected georeference at the AOI-centroid UTM origin, the imagery drape, and a mesh
  alternative pointer — with the two matching layout pointers.
- The same change established the published, versioned schema series itself, publishing v7 and
  everything up to the then-current version retroactively. Which is why the public record starts
  here.
