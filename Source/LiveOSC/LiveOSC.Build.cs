// Copyright (c) 2025 USITT Sound Commission. Licensed under the MIT License.

using UnrealBuildTool;

public class LiveOSC : ModuleRules
{
	public LiveOSC(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;

		PublicDependencyModuleNames.AddRange(new string[]
		{
			"Core",
			"CoreUObject",
			"Engine",
			"UMG",
			"OSC",
			"PropertyPath",
		});

		PrivateDependencyModuleNames.AddRange(new string[]
		{
			"Slate",
			"SlateCore",
			"InputCore",
		});
	}
}
