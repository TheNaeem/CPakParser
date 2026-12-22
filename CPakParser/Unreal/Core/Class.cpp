module CPakParser.Core;

import CPakParser.Logging;
import CPakParser.Serialization.Unversioned;

UStruct::~UStruct()
{
	while (PropertyLink)
	{
		auto LinkCopy = PropertyLink;
		PropertyLink = PropertyLink->GetNext();
		delete LinkCopy;
	}
}

void UStruct::SetSuper(UStructPtr Val)
{
	Super = Val;
}

void UStruct::SerializeScriptProperties(FArchive& Ar, UObjectPtr Object)
{
	if (Ar.UseUnversionedPropertySerialization())
	{
		FUnversionedSerializer::SerializeUnversionedProperties(*this, Ar, Object);
		return;
	}
	else
	{
		LogError("SerializeVersionedTaggedProperties not yet implemented.");
	}
	// TODO: SerializeVersionedTaggedProperties
}
