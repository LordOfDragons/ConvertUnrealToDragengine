// Copyright Epic Games, Inc. All Rights Reserved.

#include "DragengineLibrary.h"
#include "NullCrashRecoveryModule.h"
#include "NullInputModule.h"
#include "NullScriptModule.h"
#include <dragengine/deEngine.h>
#include <dragengine/systems/deInputSystem.h>
#include <dragengine/systems/deModuleSystem.h>
#include <dragengine/common/exceptions.h>
#include <dragengine/filesystem/deVFSDiskDirectory.h>
#include <delauncher/delLauncher.h>
#include <delauncher/engine/delEngineInstanceDirect.h>

DragengineLibrary::DragengineLibrary() :
	pReady(false),
	pLauncher(NULL),
	pEngineInstance(),
	pEngine(NULL),
	pEngineRunning(false),
	pFoxDll(NULL)
{
	pReady = pFindDragengine();
}

DragengineLibrary::~DragengineLibrary()
{
	DestroyEngineInstance();
}

bool DragengineLibrary::pFindDragengine()
{
	HKEY hkey;
	LONG result = RegOpenKeyEx(HKEY_LOCAL_MACHINE, TEXT("SOFTWARE\\Drag[en]gine"), 0, KEY_READ, &hkey);
	if (result != ERROR_SUCCESS)
	{
		pProblem.Append(TEXT("RegOpenKeyEx failed: "));
		pProblem.Append(pGetLastError());
		return false;
	}

	TCHAR buffer[512];
	DWORD bufferSize = sizeof(buffer);
	result = RegQueryValueEx(hkey, TEXT("PathEngine"), 0, nullptr,
		reinterpret_cast<LPBYTE>(buffer), &bufferSize);
	if (result != ERROR_SUCCESS)
	{
		pProblem.Append(TEXT("RegQueryValueEx failed: "));
		pProblem.Append(pGetLastError());
		return false;
	}

	pPathDragengine.Append(buffer);
	RegCloseKey(hkey);
	return true;
}

FString DragengineLibrary::pGetLastError()
{
	const DWORD le = GetLastError();
	if (le == 0)
	{
		return FString(TEXT("<no last error>"));
	}

	LPWSTR buf = nullptr;
	size_t size = FormatMessageA(FORMAT_MESSAGE_ALLOCATE_BUFFER | FORMAT_MESSAGE_FROM_SYSTEM
		| FORMAT_MESSAGE_IGNORE_INSERTS, NULL, le, MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT),
		(LPSTR)&buf, 0, NULL);

	FString message;
	message.Append(buf, size);
	LocalFree(buf);

	return message;
}

bool DragengineLibrary::CreateEngineInstance(const FString& dataDirectory)
{
	if (!pReady)
	{
		pProblem = TEXT("Libraries not loaded");
		return false;
	}

	if (pEngineRunning)
	{
		return true;
	}

	try
	{
		// Add the bin directory to DLL search path for other dependencies
		FString binPath = pPathDragengine + TEXT("\\Launchers\\Bin");
		AddDllDirectory(*binPath);
		
		// Preload fox-1.7.dll explicitly before creating launcher
		// This is needed because demodules.dll depends on it but Windows can't find it when loaded as a plugin
		FString foxDllPath = pPathDragengine + TEXT("\\Launchers\\Bin\\fox-1.7.dll");
		pFoxDll = LoadLibraryW(*foxDllPath);
		
		if (!pFoxDll)
		{
			pProblem = FString::Printf(TEXT("Failed to preload fox-1.7.dll from: %s (Error: %s)"), 
				*foxDllPath, *pGetLastError());
			return false;
		}
		
		// Create launcher. This sets up the VFS, logger, engine, game manager etc.
		pLauncher = new delLauncher("UEConvert", "ueconvert-engine");

		// Add file logger (logs to launcher's default log directory)
		// The launcher creates logs in C:\Users\<user>\AppData\Local\DELaunchers\Logs
		pLauncher->AddFileLogger("ueconvert-engine");

		// Set engine instance factory to use
		pLauncher->SetEngineInstanceFactory(delEngineInstanceDirect::Factory::Ref::New());

		// Prepare launher. This does various initialization steps and must be called before
		// creating the engine instance
		pLauncher->Prepare();

		// Create the engine instance using the factory.
		// Store the Ref to keep the instance alive!
		pEngineInstance = pLauncher->GetEngineInstanceFactory().
			CreateEngineInstance(*pLauncher, "ueconvert-engine");

		// Start the engine (creates OS, engine, loads modules)
		if (!pEngineInstance->StartEngine())
		{
			pProblem = TEXT("Failed to start engine instance");
			DestroyEngineInstance();
			return false;
		}

		// Register null modules
		deEngine* engine = pEngineInstance.StaticCast<delEngineInstanceDirect>()->GetEngine();
		deModuleSystem* moduleSystem = engine->GetModuleSystem();

		auto nullCrashModule = FNullCrashRecoveryModule::cModule::Ref::New(moduleSystem);
		nullCrashModule->LoadModule();
		moduleSystem->AddModule(nullCrashModule);

		auto nullInputModule = FNullInputModule::cModule::Ref::New(moduleSystem);
		nullInputModule->LoadModule();
		moduleSystem->AddModule(nullInputModule);

		auto nullScriptModule = FNullScriptModule::cModule::Ref::New(moduleSystem);
		nullScriptModule->LoadModule();
		moduleSystem->AddModule(nullScriptModule);

		// We have to set a cache application identifier for the game. The identifier is stored
		// in the "project.xml" file.
		// TODO - Generate "project.xml" in the data directory and read the identifier from
		//        there instead of hardcoding it here
		auto identifier = decUuid::Random();
		pEngineInstance->SetCacheAppID(identifier.ToHexString(false));

		// Load engine modules (loads the engine and game modules, must be called after StartEngine)
		pEngineInstance->LoadModules();

		// Activate game profile. This activates the modules and applies profile settings to the engine
		const auto &gameProfile = pLauncher->GetGameManager().GetDefaultProfile();
		gameProfile->Activate(*pLauncher, pEngineInstance);

		// Activate null modules
		pEngineInstance->ActivateModule("NullInput", "");
		pEngineInstance->ActivateModule("NullCrashRecovery", "");
		pEngineInstance->ActivateModule("NullScript", "");

		// Set the data directory. This is the same as for exporting
		pEngineInstance->SetDataDirectory(TCHAR_TO_UTF8(*dataDirectory));

		// Set up virtual file system. We can use a minimal setup here but the data directory
		// has to be writeable for storing converted files into it
		pEngineInstance->VFSAddDiskDir("/", TCHAR_TO_UTF8(*dataDirectory), false);

		// Do not capture input devices
		engine->GetInputSystem()->SetCaptureInputDevices(false);

		// Create a render window. Still required for the time being
		pEngineInstance->CreateRenderWindow(1, 1, false, "UEConvert", "");

		// Start running the game engine in non-blocking mode. This is enough for what we
		// are using it here. We are responsible to call RunSingleFrame() if we need an engine
		// module to do something which is potentially asynchronous
		if(!engine->StartRun("/scripts", "1.0", "GameApp"))
		{
			pProblem = TEXT("Failed to start engine run");
			DestroyEngineInstance();
			return false;
		}

		// We do a single update just in case
		engine->RunSingleFrame();

		// Get the engine pointer from the direct instance.
		pEngine = engine;

		// The engine is now running enough to work with it without running a game
		pEngineRunning = true;

		return true;
	}
	catch (const deException& e)
	{
		pProblem = FString(UTF8_TO_TCHAR(e.GetDescription().GetString()));
		DestroyEngineInstance();
		return false;
	}
}

void DragengineLibrary::DestroyEngineInstance()
{
	if (pEngine)
	{
		pEngine->StopRun();
	}

	if (pEngineInstance)
	{
		if (pEngineRunning)
		{
			try
			{
				pEngineInstance->StopEngine();
			}
			catch (const deException&)
			{
				// Ignore exceptions during shutdown
			}
		}
		// Release the reference-counted pointer
		pEngineInstance = delEngineInstance::Ref();
	}

	if (pLauncher)
	{
		delete pLauncher;
		pLauncher = NULL;
	}

	// Free the preloaded fox DLL
	if (pFoxDll)
	{
		FreeLibrary(pFoxDll);
		pFoxDll = NULL;
	}

	pEngine = NULL;
	pEngineRunning = false;
}

FString DragengineLibrary::GetEngineLogPath() const
{
	if (pLauncher)
	{
		const decString& logPath = pLauncher->GetPathLogs();
		return FString(UTF8_TO_TCHAR(logPath.GetString())) + TEXT("/ueconvert-engine.log");
	}
	return FString();
}
