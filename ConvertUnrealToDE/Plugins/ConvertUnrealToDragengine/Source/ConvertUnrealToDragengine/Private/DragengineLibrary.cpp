// Copyright Epic Games, Inc. All Rights Reserved.

#include "DragengineLibrary.h"
#include <DEBridge.h>

// Undefine Windows macros that conflict with Unreal
#ifdef PlaySoundW
#undef PlaySoundW
#endif

DragengineLibrary::DragengineLibrary() :
	pReady(false),
	pEngine(nullptr),
	pEngineRunning(false)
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
		pProblem = TEXT("Drag[en]gine not found");
		return false;
	}

	if (pEngineRunning)
	{
		return true;
	}

	// Create engine through DEBridge
	pEngine = DEBridge::Engine::Create("ueconvert-engine", TCHAR_TO_UTF8(*dataDirectory));
	
	if (!pEngine)
	{
		const char* error = DEBridge::Exception::GetLastError();
		pProblem = FString::Printf(TEXT("Failed to create DEBridge engine: %s"), 
			error ? UTF8_TO_TCHAR(error) : TEXT("Unknown error"));
		DEBridge::Exception::ClearLastError();
		return false;
	}

	pEngineRunning = true;
	return true;
}

void DragengineLibrary::DestroyEngineInstance()
{
	if (pEngine)
	{
		DEBridge::Engine::Destroy(pEngine);
		pEngine = nullptr;
	}
	pEngineRunning = false;
}

FString DragengineLibrary::GetEngineLogPath() const
{
	// DEBridge doesn't expose log path, return default location
	return FString(TEXT("C:\\Users\\")) + FPlatformProcess::UserName() + TEXT("\\AppData\\Local\\DELaunchers\\Logs\\ueconvert-engine.log");
}

deEngine* DragengineLibrary::GetInternalEngine() const
{
	return pEngine ? pEngine->GetInternalEngine() : nullptr;
}
