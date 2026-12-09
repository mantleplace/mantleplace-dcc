// Copyright 2026 Mantle Place LLC. Licensed under the Apache License, Version 2.0.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"

#include "MantlePlaceEditorSettings.generated.h"

/**
 * The fidelity level of the tree points an import places (MPB `levels`). The bundle publishes the
 * levels; the plugin picks one and never derives one. MAX is the entry itself, what every bundle
 * delivers; MED and MIN are fewer trees from the same ranked source, either a row prefix of the
 * one tree file (MPB 2.0) or a file of their own (older bundles).
 */
UENUM()
enum class EMantlePlaceTreeLevel : uint8
{
	Max UMETA(DisplayName = "MAX"),
	Med UMETA(DisplayName = "MED"),
	Min UMETA(DisplayName = "MIN"),
};

/**
 * The plugin's project settings, under Project Settings -> Plugins -> Mantle Place.
 *
 * `config = Game` and `defaultconfig`, so a value is written to the project's DefaultGame.ini and
 * checked in — a decision the whole team shares. Deliberately NOT per-user: two developers with
 * different content roots in one project would each import the same order to a different place, and
 * neither one's re-import would ever clean up the other's copy. That is the exact failure the
 * order-keyed identity exists to prevent, so putting the root in per-user config would reintroduce
 * it through the back door.
 *
 * The knobs here are of two kinds, and the distinction is what keeps this page from becoming a
 * junk drawer.
 *
 * **Layout policy**, of which there is exactly one: the generated content root. A studio's
 * asset-layout policy is the thing that genuinely collides with a fixed `/Game/MantlePlace`, and it
 * is about package paths. Per-asset name templates are still not offered and will not be: they
 * would make every bug report begin with "what is your template?" and make the naming gate unable
 * to say what conforming looks like.
 *
 * **Numbers the plugin would otherwise hardcode** — a loopback port range, how long to wait for the
 * platform to materialize a bundle. These are not policy about what an import produces; they are
 * facts about the machine and the network it runs on, and a hardcoded one is a value nobody can
 * change when their environment disagrees with it. Every one of them defaults to exactly what the
 * code used to hardcode, so an unconfigured project behaves as it always did, and every one falls
 * back to that default when the configured value is unusable rather than failing the operation —
 * the same rule the content root follows, for the same reason.
 */
UCLASS(config = Game, defaultconfig, meta = (DisplayName = "Mantle Place"))
class MANTLEPLACEEDITOR_API UMantlePlaceEditorSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UMantlePlaceEditorSettings();

	/**
	 * Where imported bundle content is written. One folder per order is created beneath this.
	 *
	 * Must be a mount point plus at least one segment (`/Game/MantlePlace`, `/Game/Studio/Geo`).
	 * An unusable value falls back to the default rather than failing the import — the importer
	 * creates and force-deletes a directory beneath this, and a malformed root is not a thing to
	 * resolve creatively.
	 */
	UPROPERTY(EditAnywhere, config, Category = "Import",
		meta = (DisplayName = "Generated content root"))
	FString GeneratedContentRoot;

	static FString ResolveGeneratedContentRoot();

	// --- Streaming into Cesium ------------------------------------------------------------------

	/**
	 * First loopback port the bundle stream server tries.
	 *
	 * It scans upward from here rather than binding this one and giving up, because a busy port is a
	 * local condition — another editor, another tool — and a stream that fails on it has nothing
	 * useful to tell the user. The scan is the fallback, not the configuration: this is the port to
	 * change when a whole class of machine has something else on 8088.
	 */
	UPROPERTY(EditAnywhere, config, Category = "Streaming",
		meta = (DisplayName = "Local tile server first port", ClampMin = "1024", ClampMax = "65535"))
	int32 LocalTileServerFirstPort;

	/** How many consecutive ports to try, starting at the first, before giving up. */
	UPROPERTY(EditAnywhere, config, Category = "Streaming",
		meta = (DisplayName = "Local tile server port scan count", ClampMin = "1", ClampMax = "64"))
	int32 LocalTileServerPortScanCount;

	// --- Waiting for the platform to materialize a bundle ----------------------------------------

	/** Seconds between materialize status polls. */
	UPROPERTY(EditAnywhere, config, Category = "Vault",
		meta = (DisplayName = "Materialize poll interval (seconds)", ClampMin = "0.5", ClampMax = "600"))
	float MaterializePollIntervalSeconds;

	/** Give up after this many polls — interval x this is the effective materialize timeout. */
	UPROPERTY(EditAnywhere, config, Category = "Vault",
		meta = (DisplayName = "Materialize maximum polls", ClampMin = "1", ClampMax = "100000"))
	int32 MaterializeMaxPolls;

	/** Tolerate this many consecutive failed status polls (transient network) before failing. */
	UPROPERTY(EditAnywhere, config, Category = "Vault",
		meta = (DisplayName = "Tolerated consecutive poll failures", ClampMin = "0", ClampMax = "1000"))
	int32 MaxConsecutivePollFailures;

	// --- World Partition --------------------------------------------------------------------------

	/**
	 * Landscape components per streaming proxy, per axis, when an import lands in a World Partition
	 * level. The importer splits the landscape into ALandscapeStreamingProxy actors on this grid
	 * after building it, as the engine's New Landscape tool does; a non-partitioned level ignores it.
	 *
	 * A plugin setting, not a manifest value: how a level streams is the project's decision, not the
	 * bundle's. Defaults to the engine's own default and takes the engine's own range.
	 */
	UPROPERTY(EditAnywhere, config, Category = "World Partition",
		meta = (DisplayName = "Landscape grid size (components per proxy)", ClampMin = "1", ClampMax = "16"))
	int32 WorldPartitionGridSize;

	// --- Foliage ----------------------------------------------------------------------------------

	/**
	 * Generate a PCG foliage scatter from the bundle's tree points when importing. Off by default:
	 * the scatter is opt-in, because it spawns content (a PCG volume and, in a World Partition level,
	 * PCG partition actors) a user who only wanted the terrain did not ask for. In a World Partition
	 * level the scatter is partitioned on the PCG grid and streams per cell; in a non-partitioned
	 * level it generates on the volume itself. Either way a re-import or wipe removes it.
	 */
	UPROPERTY(EditAnywhere, config, Category = "Foliage",
		meta = (DisplayName = "Generate a foliage scatter on import"))
	bool bGenerateFoliageScatter = false;

	/**
	 * Which published level of the bundle's tree points to import. MAX is every tree the bundle
	 * delivers. MED and MIN are the lighter levels the bundle publishes: the first rows of the one
	 * ranked tree file on a 2.0 bundle, or a file of their own on an older one. A level the bundle
	 * does not publish imports MAX, and the import log says so.
	 */
	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Tree points level"))
	EMantlePlaceTreeLevel FoliageTreeLevel = EMantlePlaceTreeLevel::Max;

	/**
	 * The meshes a tree point is drawn with, one picked per point. Any static mesh the project has;
	 * each is scaled to the point's published height and crown, its base on the ground. Defaults to
	 * the engine's own cone, which every project has and which carries no licence beyond the engine's.
	 */
	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Tree meshes", AllowedClasses = "/Script/Engine.StaticMesh"))
	TArray<FSoftObjectPath> FoliageTreeMeshes;

	/** The meshes a shrub point is drawn with. Empty falls back to the tree meshes. Defaults to the engine's sphere. */
	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Shrub meshes", AllowedClasses = "/Script/Engine.StaticMesh"))
	TArray<FSoftObjectPath> FoliageShrubMeshes;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Excluded land-cover classes",
		ToolTip = "Land-cover class codes no scatter point stands on. Defaults: 70 snow and ice, 80 permanent water. Built-up (50) is kept, so street trees stay; add 50 to drop trees on it. Read on every rebuild, so an edit here survives a re-import."))
	TArray<int32> FoliageExcludedLandCoverClasses;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Minimum canopy height (m)", ClampMin = "0",
		ToolTip = "At or below this canopy height a tree point is dropped."))
	double FoliageMinCanopyHeightM = DefaultFoliageMinCanopyHeightM;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Full-density canopy height (m)", ClampMin = "0",
		ToolTip = "At or above this canopy height every tree point is kept; between the two, in proportion."))
	double FoliageFullDensityCanopyHeightM = DefaultFoliageFullDensityCanopyHeightM;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Scatter density", ClampMin = "0", ClampMax = "1",
		ToolTip = "Scales the scatter's density, 0 to 1."))
	double FoliageDensityScale = DefaultFoliageDensityScale;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Broadleaved tree meshes", AllowedClasses = "/Script/Engine.StaticMesh",
		ToolTip = "The meshes a mapped broadleaved tree is drawn with. Empty falls back to the tree meshes."))
	TArray<FSoftObjectPath> FoliageBroadleavedTreeMeshes;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Needleleaved tree meshes", AllowedClasses = "/Script/Engine.StaticMesh",
		ToolTip = "The meshes a mapped needleleaved tree is drawn with. Empty falls back to the tree meshes."))
	TArray<FSoftObjectPath> FoliageNeedleleavedTreeMeshes;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Broadleaved shrub meshes", AllowedClasses = "/Script/Engine.StaticMesh",
		ToolTip = "The meshes a mapped broadleaved shrub is drawn with. Empty falls back to the shrub meshes, then the tree meshes."))
	TArray<FSoftObjectPath> FoliageBroadleavedShrubMeshes;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Needleleaved shrub meshes", AllowedClasses = "/Script/Engine.StaticMesh",
		ToolTip = "The meshes a mapped needleleaved shrub is drawn with. Empty falls back to the shrub meshes, then the tree meshes."))
	TArray<FSoftObjectPath> FoliageNeedleleavedShrubMeshes;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Mapped tree default height (m)", ClampMin = "0",
		ToolTip = "The height a mapped tree is drawn at when it states none and no canopy height stands at its trunk."))
	double FoliageMappedTreeDefaultHeightM = DefaultFoliageMappedTreeDefaultHeightM;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Mapped shrub default height (m)", ClampMin = "0",
		ToolTip = "The height a mapped shrub is drawn at when it states none and no canopy height stands at it."))
	double FoliageMappedShrubDefaultHeightM = DefaultFoliageMappedShrubDefaultHeightM;

	UPROPERTY(EditAnywhere, config, Category = "Foliage", meta = (DisplayName = "Mapped crown radius per height", ClampMin = "0",
		ToolTip = "A mapped tree's crown radius as a share of its height. A canopy point within a mapped tree's crown is not placed; a canopy point that states its own crown radius uses that instead."))
	double FoliageMappedCrownRadiusPerHeight = DefaultFoliageMappedCrownRadiusPerHeight;

	UPROPERTY(EditAnywhere, config, Category = "Import", meta = (DisplayName = "Split buildings into one actor each",
		ToolTip = "Off by default: the welded buildings mesh imports as one actor. On, each connected building becomes its own actor, grouped under one outliner folder."))
	bool bSplitBuildingsIntoActors = false;

	static constexpr double DefaultFoliageMinCanopyHeightM = 0.5;
	static constexpr double DefaultFoliageFullDensityCanopyHeightM = 3.0;
	static constexpr double DefaultFoliageDensityScale = 1.0;
	static constexpr double DefaultFoliageMappedTreeDefaultHeightM = 10.0;
	static constexpr double DefaultFoliageMappedShrubDefaultHeightM = 2.0;
	static constexpr double DefaultFoliageMappedCrownRadiusPerHeight = 0.25;
	static const TArray<int32>& DefaultFoliageExcludedLandCoverClasses()
	{
		static const TArray<int32> Classes = { 70, 80 };
		return Classes;
	}

	static const TCHAR* DefaultFoliageTreeMesh() { return TEXT("/Engine/BasicShapes/Cone.Cone"); }
	static const TCHAR* DefaultFoliageShrubMesh() { return TEXT("/Engine/BasicShapes/Sphere.Sphere"); }

	static constexpr int32 DefaultLocalTileServerFirstPort = 8088;
	static constexpr int32 DefaultLocalTileServerPortScanCount = 8;
	static constexpr float DefaultMaterializePollIntervalSeconds = 3.0f;
	static constexpr int32 DefaultMaterializeMaxPolls = 200;
	static constexpr int32 DefaultMaxConsecutivePollFailures = 5;
	static constexpr int32 DefaultWorldPartitionGridSize = 2;

	static int32 UsableLocalTileServerFirstPort(int32 Configured);

	static int32 UsableLocalTileServerPortScanCount(int32 FirstPort, int32 Configured);

	static float UsableMaterializePollIntervalSeconds(float Configured);

	static int32 UsableMaterializeMaxPolls(int32 Configured);

	static int32 UsableMaxConsecutivePollFailures(int32 Configured);

	static int32 UsableWorldPartitionGridSize(int32 Configured);

	static void ResolveLocalTileServerPortScan(int32& OutFirstPort, int32& OutPortCount);
	static float ResolveMaterializePollIntervalSeconds();
	static int32 ResolveMaterializeMaxPolls();
	static int32 ResolveMaxConsecutivePollFailures();
	static int32 ResolveWorldPartitionGridSize();

	virtual FName GetCategoryName() const override;
};
