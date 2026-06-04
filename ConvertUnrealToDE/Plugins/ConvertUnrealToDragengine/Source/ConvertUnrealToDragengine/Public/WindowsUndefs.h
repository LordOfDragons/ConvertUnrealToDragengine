// Copyright Epic Games, Inc. All Rights Reserved.
// Undefine Windows macros that conflict with Unreal Engine

#pragma once

#ifdef PlaySoundW
#undef PlaySoundW
#endif

#ifdef DeleteFile
#undef DeleteFile
#endif
