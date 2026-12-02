using MantlePlace.Core;

namespace MantlePlace.Core.Tests;

internal static class RoadSurfaceLevelTests
{
    private const string Stem = "order-7f3a";

    private static readonly string?[] Levels = ["MIN", "MED", "MAX", "ULTRA", null];
    private static readonly string?[] Names = ["A", "B", "C", "D", "E"];

    internal static int Run()
    {
        TestRun run = new();

        run.Case("Min builds the Min roads, Med adds Med, Max builds all, and unknown or missing counts as Max", () =>
        {
            run.Equal(Ordinals(At(FidelityLevel.Min, [])), "1", "Min");
            run.Equal(Ordinals(At(FidelityLevel.Med, [])), "1,2", "Med");
            run.Equal(Ordinals(At(FidelityLevel.Max, [])), "1,2,3,4,5", "Max");
            run.Equal(At(FidelityLevel.Min, []).LeftOut, 4, "four left out at Min");
            run.Equal(At(FidelityLevel.Med, []).LeftOut, 3, "three left out at Med");
            run.True(At(FidelityLevel.Min, []).LevelApplied, "the level applied");
        });

        run.Case("a table with no lowest level keeps every feature and says the level did not apply", () =>
        {
            IReadOnlyList<NewSiteBoundary> all = Missing([]);
            RoadSurfaceSelection selection = RoadSurfaceLevels.Select(null, all, 5, FidelityLevel.Min);
            run.Equal(selection.ToBuild.Count, 5, "all five");
            run.Equal(selection.LeftOut, 0, "none left out");
            run.False(selection.LevelApplied, "not applied");
            run.Equal(
                RoadSurfaceLevels.Sentence(selection, FidelityLevel.Min, 0),
                "The MIN level did not apply to the road surfaces: the file names no lowest level for them, so all were built.",
                "the sentence");
        });

        run.Case("identity does not depend on the level: Min then Max adds only what Min left out, and a repeat adds nothing", () =>
        {
            RoadSurfaceSelection min = At(FidelityLevel.Min, []);
            string[] built = [.. min.ToBuild.Select(boundary => boundary.Stamp)];
            RoadSurfaceSelection max = At(FidelityLevel.Max, built);
            run.Equal(Ordinals(max), "2,3,4,5", "only the features Min left out");
            run.Equal(max.AlreadyPresent, 1, "Min's one is present");
            run.Equal(
                min.ToBuild[0].Stamp,
                SiteBoundaryIdentity.Stamp(GroundLayer.RoadSurface, Stem, "A", 1),
                "stamped by its published index");
            string[] all = [.. Missing([]).Select(boundary => boundary.Stamp)];
            run.Equal(At(FidelityLevel.Max, all).ToBuild.Count, 0, "a repeat adds nothing");
            run.Equal(At(FidelityLevel.Min, built).ToBuild.Count, 0, "a repeat at Min adds nothing");
        });

        run.Case("the report counts the level's left-out apart from those Revit declined", () =>
        {
            RoadSurfaceSelection min = At(FidelityLevel.Min, []);
            run.Equal(
                RoadSurfaceLevels.Sentence(min, FidelityLevel.Min, 2),
                "The MIN level left out 4 road surfaces that belong to a higher level. "
                    + "Revit declined 2 road surfaces that did not lie cleanly on the terrain.",
                "both counts");
            run.Equal(
                RoadSurfaceLevels.Sentence(At(FidelityLevel.Max, []), FidelityLevel.Max, 0),
                string.Empty,
                "nothing to say at Max");
        });

        RunThreeStepCases(run);

        return run.Report("road surface levels");
    }

    private static void RunThreeStepCases(TestRun run)
    {
        run.Case("a 3.0 road step chooses its surfaces at the download's level and reads their lowest_level", () =>
        {
            foreach ((string word, FidelityLevel level) in new[] { ("Min", FidelityLevel.Min), ("Med", FidelityLevel.Med), ("Max", FidelityLevel.Max) })
            {
                ImportStep? roads = ThreeRoads(word, ImportLayerChoice.All);
                run.True(roads?.RoadSurfaceLevel == level, $"a {word} download chooses at {word}: {roads?.RoadSurfaceLevel}");
                run.Equal(roads is null ? null : RoadSurfaceLevels.LevelField(roads), "lowest_level", $"and reads lowest_level at {word}");
            }
        });

        run.Case("the level the window's row carries wins over the download's level", () =>
        {
            ImportLayerChoice choice = ImportLayerChoice.Only(
                Enum.GetValues<ImportLayer>(),
                new Dictionary<ImportLayer, FidelityLevel> { [ImportLayer.RoadSubdivisions] = FidelityLevel.Med });
            run.True(ThreeRoads("Min", choice)?.RoadSurfaceLevel == FidelityLevel.Med, "the row's Med");
            run.True(choice.Offered(ImportLayer.RoadSubdivisions) == FidelityLevel.Med, "a row the window offered");
            run.True(choice.Offered(ImportLayer.Planting) is null, "no row, no level");
        });

        run.Case("only the road surfaces choose by level; a step that does not reads no level", () =>
        {
            BundleImportPlan plan = ThreePlanTests.Plan(ThreePlanTests.Read(ThreePlanTests.Load(
                "bundle/v3-full.json",
                manifest => manifest["level"] = "Min")));
            ImportStep? water = ThreePlanTests.Step(plan, ImportStepKind.Water);
            run.True(water is not null, "the water is planned");
            run.True(water?.RoadSurfaceLevel is null, "the water takes no road level");
            run.Equal(water is null ? "x" : RoadSurfaceLevels.LevelField(water), null, "and reads no level field");
            run.True(water is not null && RoadSurfaceLevels.For(water, Levels, Missing([])) is null, "and selects nothing by level");
        });

        run.Case("a 3.0 step's selection keeps the features at or below its level, and a table naming none takes all", () =>
        {
            ImportStep? roads = ThreeRoads("Min", ImportLayerChoice.All);
            RoadSurfaceSelection? min = roads is null ? null : RoadSurfaceLevels.For(roads, Levels, Missing([]));
            run.Equal(min is null ? string.Empty : Ordinals(min), "1", "Min keeps the Min road");
            run.Equal(min?.LeftOut ?? -1, 4, "and leaves four out");

            RoadSurfaceSelection? none = roads is null ? null : RoadSurfaceLevels.For(roads, [null, null, null, null, null], Missing([]));
            run.Equal(none?.ToBuild.Count ?? -1, 5, "a table naming no level builds all five");
            run.True(none is { LevelApplied: false }, "and says the level did not apply");
        });
    }

    private static ImportStep? ThreeRoads(string level, ImportLayerChoice choice)
    {
        BundleManifest manifest = ThreePlanTests.Read(ThreePlanTests.Load(
            "bundle/v3-full.json",
            document => document["level"] = level));
        BundleImportPlan plan = BundleImportPlanner.Plan(
            manifest,
            manifest.Contents!.Files.Select(file => file.Path),
            _ => new ImageSize(1024, 1024),
            choice);
        return ThreePlanTests.Step(plan, ImportStepKind.RoadPolygons);
    }

    private static IReadOnlyList<NewSiteBoundary> Missing(IReadOnlyCollection<string> existing)
        => SiteBoundaryIdentity.NewFeatures(GroundLayer.RoadSurface, existing, Names, Stem);

    private static RoadSurfaceSelection At(FidelityLevel level, IReadOnlyCollection<string> existing)
        => RoadSurfaceLevels.Select(Levels, Missing(existing), Levels.Length, level);

    private static string Ordinals(RoadSurfaceSelection selection)
        => string.Join(",", selection.ToBuild.Select(boundary => boundary.Ordinal));
}
