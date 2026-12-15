export module CPakParser.Serialization.Unversioned;

import CPakParser.Core;

export struct FUnversionedSerializer
{
	static void SerializeUnversionedProperties(UStructPtr Struct, FArchive& Ar, UObjectPtr Object);
};