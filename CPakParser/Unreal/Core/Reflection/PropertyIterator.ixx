export module CPakParser.Reflection.PropertyIterator;

export import CPakParser.Core;

export class FPropertyIterator
{
	static constexpr int Invalid = -1;

public:

	// Runtime/CoreUObject/Private/Serialization/UnversionedPropertySerialization.cpp: FUnversionedStructSchema::Create.
	__forceinline FPropertyIterator(UStruct* InStruct)
		: Struct(InStruct), Link(InStruct->GetPropertyLink())
	{
		AdvanceToProperty();
	}

	void Next()
	{
		// Runtime/CoreUObject/Private/Serialization/UnversionedPropertySerialization.cpp: schema iteration ends at the last property.
		if (!Link)
			return;
		if (ArrayIndex + 1 == Link->GetArrayDim())
		{
			Link = Link->GetNext();
			ArrayIndex = 0;
			AdvanceToProperty();
		}
		else ++ArrayIndex;
	}

	__forceinline void operator++()
	{
		Next();
	}

	__forceinline void operator+=(int Num)
	{
		while (Num--)
			Next();
	}

	__forceinline operator bool() const
	{
		return Link;
	}

	__forceinline FProperty* operator*()
	{
		return Link;
	}

private:

	// Runtime/CoreUObject/Private/Serialization/UnversionedPropertySerialization.cpp: inherited properties are part of the schema.
	void AdvanceToProperty()
	{
		while (!Link && Struct)
		{
			Struct = Struct->GetSuper().Get();
			if (Struct)
				Link = Struct->GetPropertyLink();
		}
	}

	UStruct* Struct = nullptr;
	FProperty* Link = nullptr;
	__int32 ArrayIndex = 0;
};
