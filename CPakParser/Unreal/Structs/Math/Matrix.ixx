export module CPakParser.Math.Matrix;

import CPakParser.Core;
import CPakParser.Math.Shapes;

// Runtime/Core/Public/Math/Matrix.h: TMatrix.
export template <typename T, bool bVersioned = false>
struct TNativeMatrix
{
	T M[4][4]{};

	friend FArchive& operator<<(FArchive& Ar, TNativeMatrix& Value)
	{
		for (auto& Row : Value.M)
		{
			for (auto& Component : Row)
			{
				if constexpr (bVersioned)
					SerializeNativeReal(Ar, Component);
				else
					Ar << Component;
			}
		}
		return Ar;
	}
};
