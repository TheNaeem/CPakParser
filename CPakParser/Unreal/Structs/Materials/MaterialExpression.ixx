export module CPakParser.Materials.Expression;

import CPakParser.Core;
// Runtime/Engine/Public/Materials/MaterialExpressionIO.h: material expression input serializers.
export import CPakParser.Materials.Inputs;

export class UMaterialExpression : public UObject
{
public:

	void Serialize(FArchive& Ar) override
	{
		UObject::Serialize(Ar);
	}
};
