module;

#include "Core/Defines.h"

export module CPakParser.Reflection.OptionalProperty;

import CPakParser.Core;

export class FOptionalProperty : public FProperty
{
public:

	explicit FOptionalProperty(FProperty* InElementType) : ElementType(InElementType)
	{
	}

	__forceinline FProperty* GetElementType() const
	{
		return ElementType.get();
	}

private:

	TUniquePtr<FProperty> ElementType;
};
