# Unreal 0.10.0: release notes

The body the `unreal-0.10.0` release takes, titled `unreal-0.10.0 — Mantle Place for Unreal` and written to
[`docs/releases.md`](../../docs/releases.md), then the detail behind its mapped-tree and scatter lines.
Everything else is as in 0.9.1 ([`release-notes-0.9.1.md`](release-notes-0.9.1.md)), whose notes lead back to
what an MPB 3.0 bundle imports and what it leaves out. This is a 0.x release, not the 1.0 graduation. The
**Verification** section holds the release gate's results on the packaged zip; its published-asset and
storefront lines record the release as published. The published body cites each
pull request by its bare number, as [`docs/releases.md`](../../docs/releases.md) asks; this file links each
number instead, because a bare number in a tracked file is refused by the public-reference gate.

## The release body

```markdown
**Unreal Engine 5.8, Windows 64-bit.** Extract the zip into your project's `Plugins/` folder and open the project. [Install guide](https://github.com/mantleplace/mantleplace-dcc/blob/main/unreal/README.md#install)
Upgrade by replacing the `MantlePlace` folder.

## Upgrading from 0.9.1

- **Trees now stand on built-up land.** The scatter's default excluded land-cover classes are snow and ice (70) and permanent water (80). A tree point already needs a canopy peak of at least 3 m and canopy under it, so a point on a built-up cell is most likely a street tree. Add 50 to **Excluded land-cover classes** in Project Settings > Plugins > Mantle Place to drop them again ([796](https://github.com/mantleplace/mantleplace-dcc/pull/796)).
- **The scatter's values are project settings, not node edits.** The excluded classes, the two canopy heights and the density are written onto the scatter node on every rebuild, so an edit made on the node is replaced at the next import. Change them in the project settings and they survive a re-import ([838](https://github.com/mantleplace/mantleplace-dcc/pull/838)).
- **Download an MPB 3.0 order again to get its mapped trees.** A level downloaded by 0.9.1 holds no `Basemap/Vegetation.gpkg`, and importing the same level again reuses that download. Download another level once, then the first again if you want it ([842](https://github.com/mantleplace/mantleplace-dcc/pull/842)).

## What's new

- **Mapped trees lead the foliage scatter.** A bundle that carries `Basemap/Vegetation.gpkg` places its trees and shrubs first, as one actor kept apart for its ODbL terms; canopy points under a mapped crown are held back, so a mapped tree is not doubled by a canopy point ([839](https://github.com/mantleplace/mantleplace-dcc/pull/839), [842](https://github.com/mantleplace/mantleplace-dcc/pull/842)). **Prepare for handover** removes the mapped trees and regenerates the scatter with the canopy points they displaced.
- **A scatter that is off says so.** The import log and summary give how many tree points went to the data table and name the project setting that turns the scatter on ([838](https://github.com/mantleplace/mantleplace-dcc/pull/838)).
- **Split the buildings into one actor each.** Off by default. Turn on **Split buildings into one actor each** in the project settings and each connected building becomes its own actor, grouped under one outliner folder ([838](https://github.com/mantleplace/mantleplace-dcc/pull/838)).
- **A locked Extra is left out of the import window**, and a refusal reads neutrally ([774](https://github.com/mantleplace/mantleplace-dcc/pull/774)).
- **The round mark** shows on the **Tools** menu entry ([790](https://github.com/mantleplace/mantleplace-dcc/pull/790)).

## Known issues

- **A public-record layer shows no per-layer disclaimer.** The MPB 3.0 manifest does not carry one yet; the layer's credit and the standing notice are shown.
- **The habitat record layer is not in a level download.** The published Platform API description does not list it yet; a zip on disk that holds it draws it.

## Verification

- Built from `98749b2` on `main` (`git archive` of that commit, then `RunUAT BuildPlugin`, `Intermediate/` and every `*.pdb` removed, `LICENSE` and `TRADEMARK.md` added; 270 files). Gate result at that commit, on the Win64 zip installed clean in a fresh Unreal 5.8 project and signed in on the dev platform, one dev-built 3.0.0 order (Max, Med and Min) and one 2.2.0 order, plus the held MPB 3.0 Max bundle for the automation suite:

  - `unreal.automation-suite v1: pass, 4 of 4 assertions, unreal 5.8, bundle 3.0.0 level Max (named zip), plugin 0.10.0 (release zip MantlePlace-UE5.8-Win64-0.10.0.zip, sha256 7378cb4e8996), harness 0.25.0, 2 artefacts`
  - `unreal.import-check v2: pass, 17 of 17 assertions, unreal 5.8, bundle 3.0.0 level Max (vault order), plugin 0.10.0 (release zip MantlePlace-UE5.8-Win64-0.10.0.zip, sha256 7378cb4e8996), harness 0.25.0, 3 artefacts`
  - `unreal.import-check v2: pass, 17 of 17 assertions, unreal 5.8, bundle 3.0.0 level Med (vault order), plugin 0.10.0 (release zip MantlePlace-UE5.8-Win64-0.10.0.zip, sha256 7378cb4e8996), harness 0.25.0, 3 artefacts`
  - `unreal.import-check v2: pass, 17 of 17 assertions, unreal 5.8, bundle 3.0.0 level Min (vault order), plugin 0.10.0 (release zip MantlePlace-UE5.8-Win64-0.10.0.zip, sha256 7378cb4e8996), harness 0.25.0, 3 artefacts`
  - `unreal.import-check v2: pass, 16 of 16 assertions, unreal 5.8, bundle 2.2.0 (vault order), plugin 0.10.0 (release zip MantlePlace-UE5.8-Win64-0.10.0.zip, sha256 7378cb4e8996), harness 0.25.0, 3 artefacts`

- Live import of the Turku Castle dev bundle (MPB 3.2.0, level Max, built 2026-12-09 from `cb36715c9`) in Unreal 5.8, one editor, three imports into the same level:
  - Scatter off: the log says no trees were placed, gives 156 tree points written to `DT_TreePoints` and names the project setting.
  - Scatter on, split off: 398 of 398 mapped trees placed as one actor, 132 canopy points scattered (24 of the 156 held back under a mapped crown), the buildings as one actor.
  - Scatter on, split on, excluded classes changed to 70, 80 and 50 before the import: 173 building actors under one outliner folder, 398 mapped and 132 canopy trees again, and the project setting still read 70, 80 and 50 after the re-import.
  - The south-edge canopy cluster is four tree points in `Trees.csv` (three plateaus at 7.0 m and one at 6.97 m, about 17 m across), each placed once; the plugin does not merge them. The criterion that this cluster be one tree is unmet; the plugin places what the platform wrote.
- Published asset: (2026-12-09) downloaded from this release, its sha256 matches below. It is byte-identical to the zip the gate installed clean in a fresh Unreal 5.8 project; the downloaded copy was not installed again.
- `MantlePlace-UE5.8-Win64-0.10.0.zip` sha256 `7378cb4e89967662960bf64f148e8c7f35a0586d2fc9eb632eed069062200947`
- Storefront: submitted to Fab on 2026-12-09 from the Source zip built from the same commit (`MantlePlace-UE5.8-Source-0.10.0.zip`, sha256 `c44e60291ce38408c660887b21fdc5bca0feaef399959b7dee719597ef186ed4`), set to publish when it passes review.

Previous: [unreal-0.9.1](https://github.com/mantleplace/mantleplace-dcc/releases/tag/unreal-0.9.1)
```

## The mapped trees and the scatter

With the scatter on and a bundle that carries `Basemap/Vegetation.gpkg`, the import places the mapped trees
and shrubs first, as one actor, then the canopy points from `Landcover/Trees.csv` that no mapped crown
covers. Each canopy point is placed once: the plugin does not merge points, so how many trees a flat canopy
plateau gives is what the platform wrote to `Trees.csv`. The scatter's values are in
[`foliage-table-contract.md`](foliage-table-contract.md).
