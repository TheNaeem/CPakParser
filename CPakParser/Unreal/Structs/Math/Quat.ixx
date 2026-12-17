export module CPakParser.Math.Quat;

import <type_traits>;
import CPakParser.Core;
import CPakParser.Structs.Math;

// Runtime/Core/Public/Math/Quat.h: TQuat serialization and legacy FVector precision.
export template <typename T, bool bVersioned = std::is_same_v<T, double>>
struct TQuat
{
    static_assert(std::is_floating_point<T>::value, "TQuat only supports float and double types.");

    /** The quaternion's X-component. */
    T X;

    /** The quaternion's Y-component. */
    T Y;

    /** The quaternion's Z-component. */
    T Z;

    /** The quaternion's W-component. */
    T W;

    /** Identity quaternion. */
    static const TQuat Identity;

    __forceinline TQuat() = default;

    __forceinline TQuat(T InX, T InY, T InZ, T InW)
        : X(InX), Y(InY), Z(InZ), W(InW)
    {
    }

    __forceinline explicit TQuat(T V)
        : X(V), Y(V), Z(V), W(V)
    {
    }
    
    friend inline FArchive& operator<<(FArchive& Ar, TQuat& F)
    {
        // Runtime/Core/Public/Math/Quat.h: only the unsuffixed type widens legacy float components.
        if constexpr (bVersioned)
        {
            if (Ar.UEVer() < EUnrealEngineObjectUE5Version::LARGE_WORLD_COORDINATES)
            {
                float X, Y, Z, W;
                Ar << X << Y << Z << W;
                F = TQuat(X, Y, Z, W);
                return Ar;
            }
        }
        return Ar << F.X << F.Y << F.Z << F.W;
    }
};

export typedef TQuat<double> FQuat;
// Runtime/Core/Public/Math/Quat.h: the explicitly sized quaternion uses double components.
export typedef TQuat<double, false> FQuat4d;
export typedef TQuat<float> FQuat4f;
