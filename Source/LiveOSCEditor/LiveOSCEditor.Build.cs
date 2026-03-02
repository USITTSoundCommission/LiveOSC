// Copyright (c) 2026 SpatialFabric Contributors. Licensed under the MIT License.

using UnrealBuildTool;

public class LiveOSCEditor : ModuleRules
{
    public LiveOSCEditor(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

        PublicDependencyModuleNames.AddRange(new string[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "UMG",
            "LiveOSC",
        });

        PrivateDependencyModuleNames.AddRange(new string[]
        {
            "EditorSubsystem",
            "PropertyEditor",
            "Slate",
            "SlateCore",
            "InputCore",
            "UnrealEd",
            "Blutility",
            "LevelEditor",
            "EditorFramework",
            "OSC",
            "WorkspaceMenuStructure",
            "ToolMenus",
        });
    }
}
