// Copyright Epic Games, Inc. All Rights Reserved.

using System.IO;
using System.Diagnostics;
using UnrealBuildTool;
using Microsoft.Extensions.Logging;

public class ConvertUnrealToDragengine : ModuleRules
{
	public ConvertUnrealToDragengine(ReadOnlyTargetRules Target) : base(Target)
	{
		PCHUsage = ModuleRules.PCHUsageMode.UseExplicitOrSharedPCHs;
		
		// Enable exceptions and RTTI for Drag[en]gine compatibility
		bEnableExceptions = true;
		bUseRTTI = true;

		// Disable unity build to avoid Windows macro conflicts
		bUseUnity = false;
		// Force include WindowsUndefs.h to undefine conflicting Windows macros

		// Build DEBridge DLL first
		BuildDEBridge(Target);

		PublicAdditionalLibraries.AddRange(
			new string[] {
				Path.Combine(ModuleDirectory, "..", "..", "Binaries", "Win64", "DEBridge.lib"),
				Path.Combine(ModuleDirectory, "ThirdParty", "Dragengine", "lib", "dragengine.lib"),
				Path.Combine(ModuleDirectory, "ThirdParty", "Dragengine", "lib", "delauncher.lib")
			}
			);

		PublicIncludePaths.AddRange(
			new string[] {
				Path.Combine(ModuleDirectory, "..", "..", "DEBridge", "Include")
			}
			);


		PrivateIncludePaths.AddRange(
			new string[] {
				Path.Combine(ModuleDirectory, "ThirdParty", "Dragengine", "include")
			}
			);


		PublicDependencyModuleNames.AddRange(
			new string[]
			{
				"Core",
				// ... add other public dependencies that you statically link with here ...
			}
			);


		PrivateDependencyModuleNames.AddRange(
			new string[]
			{
				"Projects",
				"InputCore",
				"EditorFramework",
				"UnrealEd",
				"ToolMenus",
				"CoreUObject",
				"Engine",
				"Slate",
				"SlateCore",
				"AssetRegistry",
				"AssetTools",
				"ContentBrowser",
				"DesktopPlatform",
				"MainFrame",
				"Json",
				"JsonUtilities",
			}
			);

		DynamicallyLoadedModuleNames.AddRange(
			new string[]
			{
			}
			);
	}

	private void BuildDEBridge(ReadOnlyTargetRules Target)
	{
		string ProjectPath = Path.Combine(ModuleDirectory, "..", "..", "DEBridge", "DEBridge.vcxproj");
		string OutputDir = Path.Combine(ModuleDirectory, "..", "..", "Binaries", "Win64");
		
		//Logger.LogInformation("==== [DEBridge] Target Project Path: {0} ====", ProjectPath);
		//Logger.LogInformation("==== [DEBridge] Target Output Path: {0} ====", OutputDir);
		
		// Determine configuration
		string Config = Target.Configuration == UnrealTargetConfiguration.Shipping ? "Shipping" : "Development";
		
		// Ensure output directory exists
		string DllBuildArtifactDir = Path.GetFullPath(Path.Combine(ModuleDirectory, "..", "..", "ThirdParty", "DEBridge", "bin", Config));
		Directory.CreateDirectory(DllBuildArtifactDir);

		// Find MSBuild
		string MSBuildPath = @"C:\Program Files\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe";
		if (!File.Exists(MSBuildPath))
		{
			MSBuildPath = @"C:\Program Files (x86)\Microsoft Visual Studio\2019\Community\MSBuild\Current\Bin\MSBuild.exe";
		}
		
		if (File.Exists(MSBuildPath) && File.Exists(ProjectPath))
		{
			ProcessStartInfo StartInfo = new ProcessStartInfo();
			StartInfo.FileName = MSBuildPath;
			StartInfo.Arguments = string.Format("\"{0}\" /p:Configuration={1} /p:Platform=x64 /p:OutDir=\"{2}\\\\\" /t:Build /v:minimal", 
				ProjectPath, Config, DllBuildArtifactDir);
			StartInfo.UseShellExecute = false;
			StartInfo.CreateNoWindow = true;
			StartInfo.RedirectStandardOutput = true;
			StartInfo.RedirectStandardError = true;

			using (Process Process = new Process())
			{
				Process.StartInfo = StartInfo;
				Process.Start();
				
				// Wait for build to complete
				string Output = Process.StandardOutput.ReadToEnd();
				string Errors = Process.StandardError.ReadToEnd();
				Process.WaitForExit();
				
				if (Process.ExitCode != 0)
				{
					System.Console.WriteLine("DEBridge build output: " + Output);
					System.Console.WriteLine("DEBridge build errors: " + Errors);
					throw new BuildException("Failed to build DEBridge.dll");
				}
			}
			
			// DEBridge.vcxproj outputs directly to DllBuildArtifactDir (Binaries/Win64)
			// Just verify the DLL was built successfully
			string DestDll = Path.Combine(DllBuildArtifactDir, "DEBridge.dll");
			
			if (!File.Exists(DestDll))
			{
				throw new BuildException("DEBridge.dll was not created at: " + DestDll);
			}
			
			// Source file is now securely located in the isolated ThirdParty directory
			string SourceDllPath = Path.Combine(DllBuildArtifactDir, "DEBridge.dll");
			
			if (!File.Exists(SourceDllPath))
			{
				throw new BuildException("DEBridge.dll was not created at: " + SourceDllPath);
			}
			
			// Target path maps explicitly to Unreal's managed binary output directory
			string StagingTargetLocation = Path.Combine("$(BinaryOutputDir)", "DEBridge.dll");
			
			// This copy operation will safely register for both development iteration and distribution packaging loops
			RuntimeDependencies.Add(StagingTargetLocation, SourceDllPath);
		}
		else
		{
			throw new BuildException("Could not find MSBuild or DEBridge.vcxproj");
		}
	}
}



