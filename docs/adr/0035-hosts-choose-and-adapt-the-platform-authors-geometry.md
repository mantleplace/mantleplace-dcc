---
name: adr-0035-hosts-choose-and-adapt-the-platform-authors-geometry
description: A host plugin may choose which published features to build and adapt them to its own limits, reporting every feature it declines; only the platform creates or changes geometry and meaning. Read before a plugin drops, filters, merges, simplifies or reshapes anything a bundle publishes, and before asking the platform for a lighter file that a published attribute could already select.
status: accepted
---

# 35. Hosts choose and adapt; the platform authors geometry

Date: 2026-12-01

## Status

Accepted. Decided by the founder. Narrows `HPS-03` and the thin-client boundary in the root `CLAUDE.md` by
saying what a host may do with published features, which neither said; it leaves `HPS-33`'s apply-verbatim
rule for placement values as it stands.

## Context

A Revit import of a 3.0 bundle cut every road surface the platform published, at about 0.4 s each, at every
level. In 3.0 a GeoPackage is byte-identical at all three levels, so the level a curator chose never reached
the road surfaces, although each polygon carries the lightest level it belongs to. On a 2 km² downtown order
that was 1,023 polygons where Min needed 17.

The fix was for the plugin to build only the polygons at or below the chosen level. That raised a wider
question nothing had answered: the boundary rules forbid deriving placement values and carrying a
geoprocessing stack, but do they also forbid a host from leaving features out, or from reshaping geometry to
suit the host? Without an answer, every performance fix in a host stalls on it.

The two directions were weighed:

- **For a host changing data:** a plugin fix reaches bundles already in curators' vaults, where a platform fix
  reaches only new builds; what is expensive is the host's own business (a toposolid subdivision costs Revit
  what a mesh section does not cost Unreal); and a choice made at import, such as major roads only, can only
  be offered by the client.
- **Against:** five hosts in three languages would each re-implement dissolve or simplify and drift apart, so
  one order would show different roads in two hosts used by one team, the failure `HPS-33` was written
  against; reshaping geometry needs a geometry library in every host, which `HPS-03` rejects; a host that
  invents geometry can no longer say that what it built is what was published; and a plugin release waits on
  storefront review where a platform fix ships with the next build. The fork concern does not weigh here:
  filtering and dissolving are commodity code.

## Decision

**A host chooses and adapts; only the platform authors.**

- **A host may choose which published features to build,** by a published attribute (a class, the lightest
  level a feature belongs to) or by the curator's choice at import.
- **A host may adapt published geometry to its own limits:** split, batch and order it, and decline a feature
  below a tolerance the host measured. Every declined feature is counted in the import's closing report.
- **A host may not create geometry the bundle lacks** (buffer, dissolve or union, simplify, clip), **nor
  change meaning** (reclassify, merge classes, compute a placement value). A need of that kind is a request to
  the platform, which builds it once for every host.

## Consequences

- A host applies the chosen level to any layer whose features carry their lightest level, georeferenced files
  included, without waiting for a level-built file.
- Geometry a published layer gets wrong, such as slivers left by the platform's own overlay, is fixed where it
  is made. A host may decline such pieces in bundles already published, as counted declines, and never
  repairs them.
- A reviewer refuses a patch that reshapes published geometry in a host, as it refuses one that re-derives a
  placement value.
