using System.Globalization;

namespace MantlePlace.Core;

public sealed record RoadSurfaceSelection(
    IReadOnlyList<NewSiteBoundary> ToBuild,
    int AlreadyPresent,
    int LeftOut,
    bool LevelApplied);

public static class RoadSurfaceLevels
{
    public static bool Keeps(string? lowestLevel, FidelityLevel chosen)
    {
        FidelityLevel lowest = FidelityLevelNames.TryParse(lowestLevel, out FidelityLevel parsed) && parsed != FidelityLevel.Raw
            ? parsed
            : FidelityLevel.Max;
        FidelityLevel effective = chosen == FidelityLevel.Raw ? FidelityLevel.Max : chosen;
        return Weight(lowest) <= Weight(effective);
    }

    public static RoadSurfaceSelection Select(
        IReadOnlyList<string?>? lowestLevels,
        IReadOnlyList<NewSiteBoundary> missing,
        int featureCount,
        FidelityLevel chosen)
    {
        ArgumentNullException.ThrowIfNull(missing);

        if (lowestLevels is null)
        {
            return new RoadSurfaceSelection(missing, featureCount - missing.Count, 0, LevelApplied: false);
        }

        bool[] kept = [.. lowestLevels.Select(level => Keeps(level, chosen))];
        List<NewSiteBoundary> toBuild = [.. missing.Where(boundary => kept[boundary.Ordinal - 1])];
        int keptCount = kept.Count(keep => keep);
        return new RoadSurfaceSelection(
            toBuild,
            AlreadyPresent: keptCount - toBuild.Count,
            LeftOut: missing.Count - toBuild.Count,
            LevelApplied: true);
    }

    public static string Sentence(RoadSurfaceSelection selection, FidelityLevel chosen, int declined)
    {
        ArgumentNullException.ThrowIfNull(selection);

        string level = FidelityLevelNames.Token(chosen);
        string left = !selection.LevelApplied
            ? string.Format(
                CultureInfo.InvariantCulture,
                "The {0} level did not apply to the road surfaces: the file names no lowest level for them, so all were built.",
                level)
            : selection.LeftOut > 0
                ? string.Format(
                    CultureInfo.InvariantCulture,
                    "The {0} level left out {1:N0} road surfaces that belong to a higher level.",
                    level,
                    selection.LeftOut)
                : string.Empty;
        string refused = declined > 0
            ? string.Format(
                CultureInfo.InvariantCulture,
                "Revit declined {0:N0} road surfaces that did not lie cleanly on the terrain.",
                declined)
            : string.Empty;
        return string.Join(" ", new[] { left, refused }.Where(part => part.Length > 0));
    }

    private static int Weight(FidelityLevel level) => level switch
    {
        FidelityLevel.Min => 0,
        FidelityLevel.Med => 1,
        _ => 2,
    };
}
