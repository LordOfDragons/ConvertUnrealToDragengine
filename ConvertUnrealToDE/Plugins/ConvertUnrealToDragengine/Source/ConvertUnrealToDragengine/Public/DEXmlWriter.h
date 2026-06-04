// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "dragengine/common/xmlparser/decXmlWriter.h"
#include "dragengine/common/file/decMemoryFile.h"
#include "dragengine/common/file/decMemoryFileWriter.h"
#include "dragengine/deTUniqueReference.h"

/**
 * Utility class for writing Drag[en]gine XML files using the native decXmlWriter.
 * Wraps Drag[en]gine's decXmlWriter to provide an Unreal-friendly API.
 */
class CONVERTUNREALTODRAGENGINE_API FDEXmlWriter
{
public:
	FDEXmlWriter();
	~FDEXmlWriter();

	void BeginDocument(const FString& Encoding = TEXT("UTF-8"));
	void BeginElement(const FString& ElementName);
	void BeginElement(const FString& ElementName, const TArray<TPair<FString, FString>>& Attributes);
	void AddAttribute(const FString& Name, const FString& Value);
	void AddEmptyElement(const FString& ElementName, const TArray<TPair<FString, FString>>& Attributes);

	// Named overloads to avoid const wchar_t* ambiguity
	void AddElementString(const FString& Name, const FString& Value);
	void AddElementFloat(const FString& Name, float Value, int32 Precision = 6);
	void AddElementInt(const FString& Name, int32 Value);
	void AddElementBool(const FString& Name, bool Value);

	void AddComment(const FString& Comment);
	void AddText(const FString& Text);
	void EndElement();
	void EndDocument();

	const FString& GetString() const { return XmlString; }
	bool SaveToFile(const FString& FilePath);

	static FString EscapeXml(const FString& Input);
	static FString MakeIdentifier(const FString& Input);

private:
	FString XmlString;
	decMemoryFile::Ref MemoryFile;
	decMemoryFileWriter::Ref MemoryWriter;
	deTUniqueReference<decXmlWriter> XmlWriter;
	TArray<FString> ElementStack;
	bool bInOpeningTag;

	void EnsureWriter();
	FString GetMemoryContents();
};
