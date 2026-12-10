using System.Text.Json.Nodes;
using MantlePlace.Core;

namespace MantlePlace.Core.Tests;

internal static class ManifestThreeMinorShapeTests
{
    private const string Bundle = "bundle/v3-vegetation.json";
    private const string SourceBundle = "bundle/v3-elevation-source.json";
    private const string SourceRaster = "Elevation/Source.tif";
    private const string ElevationRaster = "Elevation/Elevation.tif";

    internal static int Run()
    {
        TestRun run = new();

        run.Case("a 3.2.0 manifest is read, and its mapped vegetation pair is found by its catalog name", () =>
        {
            BundleManifest manifest = ThreePlanTests.Read(ThreePlanTests.Load(Bundle));

            run.True(manifest.IsValid, $"accepted (rejected with: {manifest.Error})");
            run.Equal(manifest.Version, "3.2.0", "the version, verbatim");
            foreach (string path in new[] { "Basemap/Vegetation.gpkg", "Basemap/Vegetation.dxf" })
            {
                BundleFile? file = manifest.Contents?.Find(path);
                run.True(file is not null, $"{path} is found");
                run.True(file?.Family == FileFamily.Georeferenced, $"{path} is georeferenced");
                run.True(file?.Count == 340L, $"{path} states its feature count");
            }
        });

        run.Case("the catalog entry key layer_counts is ignored by the reader and the import plan", () =>
        {
            BundleManifest manifest = ThreePlanTests.Read(ThreePlanTests.Load(Bundle));
            BundleManifest without = ThreePlanTests.Read(ThreePlanTests.Load(Bundle, WithoutLayerCounts));

            run.True(manifest.IsValid, $"accepted (rejected with: {manifest.Error})");
            run.Equal(
                string.Join(",", ThreePlanTests.Plan(manifest).Steps.Select(step => step.EntryName)),
                string.Join(",", ThreePlanTests.Plan(without).Steps.Select(step => step.EntryName)),
                "the plan is the same with and without the key");
        });

        run.Case("a 3.1.0 elevation source raster and the four optional fill fields are read without refusal", () =>
        {
            BundleManifest manifest = ThreePlanTests.Read(ThreePlanTests.Load(SourceBundle));
            BundleImportPlan plan = ThreePlanTests.Plan(manifest);
            BundleImportPlan plain = ThreePlanTests.Plan(ThreePlanTests.Read(ThreePlanTests.Load(SourceBundle, ThreePlanTests.WithoutSourceAndFill)));

            run.True(manifest.IsValid, $"accepted (rejected with: {manifest.Error})");
            run.Equal(manifest.Version, "3.1.0", "the version, verbatim");
            run.True(manifest.Contents?.Find(SourceRaster) is not null, "Elevation/Source.tif is found by its catalog name");
            run.True(manifest.Contents?.Find(ElevationRaster) is not null, "Elevation/Elevation.tif is still found");
            run.False(plan.Steps.Any(step => step.EntryName == SourceRaster), "the source raster is not an import step");
            run.Equal(
                string.Join(",", plan.Steps.Select(step => step.EntryName)),
                string.Join(",", plain.Steps.Select(step => step.EntryName)),
                "the plan is the same as without the source raster and fill fields");
        });

        return run.Report("manifest 3.1 and 3.2 shape");
    }

    private static void WithoutLayerCounts(JsonObject manifest)
    {
        foreach ((string _, JsonNode? entry) in manifest["catalog"]!.AsObject())
        {
            entry!.AsObject().Remove("layer_counts");
        }
    }
}
