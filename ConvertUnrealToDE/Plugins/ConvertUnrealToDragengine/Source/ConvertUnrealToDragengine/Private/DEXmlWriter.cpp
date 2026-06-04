// Copyright Epic Games, Inc. All Rights Reserved.

#include "DEXmlWriter.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "HAL/PlatformFileManager.h"
#include "dragengine/common/file/decDiskFileWriter.h"
#include "dragengine/common/string/decString.h"
#include "dragengine/deTUniqueReference.h"

// Undefine Windows macros that conflict with Unreal
#ifdef PlaySoundW
#undef PlaySoundW
#endif

FDEXmlWriter::FDEXmlWriter()
	: bInOpeningTag(false)
{
}

FDEXmlWriter::~FDEXmlWriter()
{
	// All members are smart pointers, automatically cleaned up
}

void FDEXmlWriter::EnsureWriter()
{
	if (!MemoryFile)
	{
		MemoryFile = decMemoryFile::Ref::New("");
		MemoryWriter = decMemoryFileWriter::Ref::New(MemoryFile, false);
	}
	if (!XmlWriter)
	{
		XmlWriter = deTUniqueReference<decXmlWriter>::New(MemoryWriter);
	}
}

void FDEXmlWriter::BeginDocument(const FString& Encoding)
{
	// Reset state - smart pointers handle cleanup automatically
	XmlWriter.Clear();
	MemoryWriter = nullptr;
	MemoryFile = nullptr;
	
	ElementStack.Empty();
	bInOpeningTag = false;
	XmlString.Empty();
	
	EnsureWriter();
	XmlWriter->WriteXMLDeclaration();
}

void FDEXmlWriter::BeginElement(const FString& ElementName)
{
	EnsureWriter();
	
	if (bInOpeningTag)
	{
		XmlWriter->WriteOpeningTagEnd(false, true);
		bInOpeningTag = false;
	}
	
	std::string StdName(TCHAR_TO_UTF8(*ElementName));
	XmlWriter->WriteOpeningTagStart(StdName.c_str(), true);
	ElementStack.Add(ElementName);
	bInOpeningTag = true;
}

void FDEXmlWriter::BeginElement(const FString& ElementName, const TArray<TPair<FString, FString>>& Attributes)
{
	EnsureWriter();
	
	if (bInOpeningTag)
	{
		XmlWriter->WriteOpeningTagEnd(false, true);
		bInOpeningTag = false;
	}
	
	std::string StdName(TCHAR_TO_UTF8(*ElementName));
	XmlWriter->WriteOpeningTagStart(StdName.c_str(), true);
	
	for (const TPair<FString, FString>& Attr : Attributes)
	{
		std::string StdAttrName(TCHAR_TO_UTF8(*Attr.Key));
		std::string StdAttrValue(TCHAR_TO_UTF8(*Attr.Value));
		XmlWriter->WriteAttributeString(StdAttrName.c_str(), StdAttrValue.c_str());
	}
	
	XmlWriter->WriteOpeningTagEnd(false, true);
	ElementStack.Add(ElementName);
	bInOpeningTag = false;
}

void FDEXmlWriter::AddAttribute(const FString& Name, const FString& Value)
{
	if (bInOpeningTag)
	{
		std::string StdName(TCHAR_TO_UTF8(*Name));
		std::string StdValue(TCHAR_TO_UTF8(*Value));
		XmlWriter->WriteAttributeString(StdName.c_str(), StdValue.c_str());
	}
}

void FDEXmlWriter::AddEmptyElement(const FString& ElementName, const TArray<TPair<FString, FString>>& Attributes)
{
	EnsureWriter();
	
	if (bInOpeningTag)
	{
		XmlWriter->WriteOpeningTagEnd(false, true);
		bInOpeningTag = false;
	}
	
	std::string StdName(TCHAR_TO_UTF8(*ElementName));
	
	if (Attributes.Num() > 0)
	{
		XmlWriter->WriteOpeningTagStart(StdName.c_str(), true);
		
		for (const TPair<FString, FString>& Attr : Attributes)
		{
			std::string StdAttrName(TCHAR_TO_UTF8(*Attr.Key));
			std::string StdAttrValue(TCHAR_TO_UTF8(*Attr.Value));
			XmlWriter->WriteAttributeString(StdAttrName.c_str(), StdAttrValue.c_str());
		}
		
		XmlWriter->WriteOpeningTagEnd(true, true);
	}
	else
	{
		XmlWriter->WriteOpeningTag(StdName.c_str(), true, true, true);
	}
}

void FDEXmlWriter::AddElementString(const FString& Name, const FString& Value)
{
	EnsureWriter();
	
	if (bInOpeningTag)
	{
		XmlWriter->WriteOpeningTagEnd(false, true);
		bInOpeningTag = false;
	}
	
	std::string StdName(TCHAR_TO_UTF8(*Name));
	std::string StdValue(TCHAR_TO_UTF8(*Value));
	
	XmlWriter->WriteOpeningTag(StdName.c_str(), false, true, false);
	XmlWriter->WriteTextString(StdValue.c_str());
	XmlWriter->WriteClosingTag(StdName.c_str(), false, true);
}

void FDEXmlWriter::AddElementFloat(const FString& Name, float Value, int32 Precision)
{
	EnsureWriter();
	
	if (bInOpeningTag)
	{
		XmlWriter->WriteOpeningTagEnd(false, true);
		bInOpeningTag = false;
	}
	
	std::string StdName(TCHAR_TO_UTF8(*Name));
	
	XmlWriter->WriteOpeningTag(StdName.c_str(), false, true, false);
	XmlWriter->WriteTextFloat(Value);
	XmlWriter->WriteClosingTag(StdName.c_str(), false, true);
}

void FDEXmlWriter::AddElementInt(const FString& Name, int32 Value)
{
	EnsureWriter();
	
	if (bInOpeningTag)
	{
		XmlWriter->WriteOpeningTagEnd(false, true);
		bInOpeningTag = false;
	}
	
	std::string StdName(TCHAR_TO_UTF8(*Name));
	
	XmlWriter->WriteOpeningTag(StdName.c_str(), false, true, false);
	XmlWriter->WriteTextInt(Value);
	XmlWriter->WriteClosingTag(StdName.c_str(), false, true);
}

void FDEXmlWriter::AddElementBool(const FString& Name, bool Value)
{
	EnsureWriter();
	
	if (bInOpeningTag)
	{
		XmlWriter->WriteOpeningTagEnd(false, true);
		bInOpeningTag = false;
	}
	
	std::string StdName(TCHAR_TO_UTF8(*Name));
	
	XmlWriter->WriteOpeningTag(StdName.c_str(), false, true, false);
	XmlWriter->WriteTextBool(Value);
	XmlWriter->WriteClosingTag(StdName.c_str(), false, true);
}

void FDEXmlWriter::AddComment(const FString& Comment)
{
	EnsureWriter();
	
	if (bInOpeningTag)
	{
		XmlWriter->WriteOpeningTagEnd(false, true);
		bInOpeningTag = false;
	}
	
	// Write comment manually since decXmlWriter doesn't have WriteComment
	XmlWriter->WriteIndent();
	std::string StdComment(TCHAR_TO_UTF8(*Comment));
	std::string FullComment = std::string("<!-- ") + StdComment + std::string(" -->\n");
	
	// Write raw text to the underlying file writer
	MemoryWriter->Write(FullComment.c_str(), FullComment.length());
}

void FDEXmlWriter::AddText(const FString& Text)
{
	EnsureWriter();
	
	if (bInOpeningTag)
	{
		XmlWriter->WriteOpeningTagEnd(false, false);
		bInOpeningTag = false;
	}
	
	std::string StdText(TCHAR_TO_UTF8(*Text));
	XmlWriter->WriteTextString(StdText.c_str());
}

void FDEXmlWriter::EndElement()
{
	if (ElementStack.Num() == 0)
	{
		return;
	}
	
	EnsureWriter();
	
	FString ElementName = ElementStack.Pop();
	std::string StdName(TCHAR_TO_UTF8(*ElementName));
	
	if (bInOpeningTag)
	{
		// Empty element
		XmlWriter->WriteOpeningTagEnd(true, true);
		bInOpeningTag = false;
	}
	else
	{
		XmlWriter->WriteClosingTag(StdName.c_str(), true, true);
	}
}

void FDEXmlWriter::EndDocument()
{
	while (ElementStack.Num() > 0)
	{
		EndElement();
	}
}

FString FDEXmlWriter::GetMemoryContents()
{
	if (!MemoryFile)
	{
		return FString();
	}
	
	// Get the data from memory file
	const char* Data = MemoryFile->GetPointer();
	int32 Length = MemoryFile->GetLength();
	
	// Convert from UTF-8 to FString
	return FString(UTF8_TO_TCHAR(Data));
}

bool FDEXmlWriter::SaveToFile(const FString& FilePath)
{
	// Cache the XML string if not already done
	if (XmlString.IsEmpty() && MemoryWriter)
	{
		XmlString = GetMemoryContents();
	}
	
	FString Dir = FPaths::GetPath(FilePath);
	if (!Dir.IsEmpty() && !FPlatformFileManager::Get().GetPlatformFile().CreateDirectoryTree(*Dir))
	{
		return false;
	}

	return FFileHelper::SaveStringToFile(XmlString, *FilePath, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
}

FString FDEXmlWriter::EscapeXml(const FString& Input)
{
	// decXmlWriter handles escaping automatically, but keep this for compatibility
	FString Result = Input;
	Result.ReplaceInline(TEXT("&"), TEXT("&amp;"));
	Result.ReplaceInline(TEXT("<"), TEXT("&lt;"));
	Result.ReplaceInline(TEXT(">"), TEXT("&gt;"));
	Result.ReplaceInline(TEXT("'"), TEXT("&apos;"));
	Result.ReplaceInline(TEXT("\""), TEXT("&quot;"));
	return Result;
}

FString FDEXmlWriter::MakeIdentifier(const FString& Input)
{
	FString Result;
	Result.Reserve(Input.Len());

	for (int32 i = 0; i < Input.Len(); i++)
	{
		TCHAR c = Input[i];
		if (FChar::IsAlnum(c) || c == TEXT('_') || c == TEXT('-') || c == TEXT('.'))
		{
			Result.AppendChar(c);
		}
		else
		{
			Result.AppendChar(TEXT('_'));
		}
	}

	if (Result.Len() > 0 && FChar::IsDigit(Result[0]))
	{
		Result.InsertAt(0, TEXT('_'));
	}

	return Result;
}
