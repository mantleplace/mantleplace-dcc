---
name: adr-0036-an-import-takes-no-longer-than-the-build
description: A host's default import, at the level the platform recommends for that host, takes no longer than the platform's published build target for the order's size — 180 s for a free 0.25 km² order, 300 s at 2 km² — fixed numbers, never the live build time. Max is gated only on the free order and otherwise shows its estimate before it starts. Read before setting a performance bar for an import, choosing what a level must cut, or calling a slow import acceptable.
status: accepted
---

# 36. An import takes no longer than the build

Date: 2026-12-01

## Status

Accepted. Decided by the founder. Replaces the per-step bars a performance ticket used to set for itself with
one budget per order size; the 300 s bar for a 2 km² order, set when the whole Revit import was first brought
under five minutes, is kept as this budget's 2 km² value.

## Context

Each slow step of a Revit import had been given its own bar, chosen ticket by ticket: five minutes for a whole
import, then 120 s for the road surfaces alone at Max. Nothing tied those numbers to what a curator
experiences, so each new bar was argued afresh.

The founder's principle is that a curator should not wait longer at the desk than the platform took to build
the order. Taken literally, the live build time fails as a bar: the platform keeps getting faster, so a
platform speed-up would fail an unchanged import; the platform builds in parallel in the cloud and its time per
km² falls as orders grow, while a host import runs one thread on the curator's machine and grows with the
features in the order; and the same import differs about twofold between Revit years.

The platform publishes build targets by order size. At 2 km² its target is five minutes at p95, the bar the
Revit import already met at its default levels, and a free 0.25 km² order builds in about two minutes at p90
against a three-minute target.

## Decision

**A host's default import takes no longer than the platform's published build target for the order's size.**

- **The budget is a fixed number per size band,** changed only by a decision: **180 s** for a free 0.25 km²
  order, **300 s** at 2 km². It is never the live build time.
- **It applies to a default import at the level the platform recommends for that host,** every default box
  ticked, in every supported host version.
- **The recommended level is how the budget holds as orders grow:** the platform recommends the heaviest level
  whose measured cost in that host fits the budget.
- **Max is gated only on the free 0.25 km² order,** which is delivered at full quality, at 180 s. On a larger
  order Max is outside the budget and shows its estimated time before the import starts.
- **Sizes above 2 km² have no budget yet;** each gets one when an import of that size has been measured in a
  host.

## Rejected

- **The live build time as the bar,** for the three reasons in the context.
- **A bar per step, set by each ticket,** because the next ticket argues it again and nothing ties it to the
  curator's wait.
- **Gating Max at every size,** because the platform's cost grows sub-linearly with area and a host's does
  not; holding Max to the budget at 64 km² would forbid Max on large orders rather than speed it up.

## Consequences

- A performance ticket states its bar as this budget for the sizes it touches.
- The platform's level recommendation needs each host's measured cost per level, so the hosts' timing runs feed
  it.
- A host that misses the budget at its recommended level is a defect, whatever step is slow.
