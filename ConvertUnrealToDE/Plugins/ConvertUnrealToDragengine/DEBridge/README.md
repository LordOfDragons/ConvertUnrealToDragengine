# DEBridge DLL

## Purpose

DEBridge is a memory-safe bridge DLL that isolates Drag[en]gine memory management from Unreal Engine's custom allocators. This solves the heap corruption issue caused by allocator mismatches across DLL boundaries.

## Architecture

```
Unreal Plugin → DEBridge.dll → dragengine.dll
                              → delauncher.dll
```

- **Unreal Plugin**: Uses Unreal's memory management (custom operators new/delete)
- **DEBridge.dll**: Compiled with standard C++ allocators, compatible with Drag[en]gine
- **Drag[en]gine**: Uses standard allocators

## Key Features

1. **Memory Isolation**: All Drag[en]gine objects are allocated/deallocated within DEBridge
2. **Opaque Handles**: Plugin only receives void* handles, never directly manipulates Drag[en]gine objects
3. **Builder Pattern**: Plugin implements builder interfaces, DEBridge wraps them for Drag[en]gine
4. **Exception Safety**: All exceptions caught and converted to error strings

## Build Configuration

DEBridge uses similar settings to dragengine.sln:
- C++20 standard
- RTTI enabled
- Exceptions enabled (Sync)
- RuntimeLibrary: MultiThreadedDLL (/MD)
- No precompiled headers
- No Unreal macros or memory management

## Usage in Plugin

Instead of directly using dragengine types:
```cpp
// OLD (causes heap corruption):
deModel::Ref model = modelMgr.CreateModel(...);

// NEW (memory-safe):
DEBridge::ModelHandle model = DEBridge::Model::Create(engine, path, builder);
```

All Drag[en]gine memory stays in DEBridge, eliminating allocator mismatch.
