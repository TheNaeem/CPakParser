export module CPakParser.Misc.FGuid;

import <string>;

export struct FGuid
{
	int32_t A, B, C, D;

	constexpr FGuid(int32_t InA, int32_t InB, int32_t InC, int32_t InD)
		: A(InA), B(InB), C(InC), D(InD)
	{ }

	FGuid() :
		A(0),
		B(0),
		C(0),
		D(0)
	{
	}

	FGuid(std::string HexString) : FGuid()
	{
		Parse(HexString, *this);
	}

	// Runtime/Core/Private/Misc/Guid.cpp: FGuid::Parse. Accepts plain digits, with or without hyphens and braces.
	static bool Parse(std::string HexString, FGuid& OutGuid)
	{
		std::erase_if(HexString, [](char Char) { return Char == '-' || Char == '{' || Char == '}'; });
		if (HexString.size() != 32 || HexString.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos)
			return false;

		const auto ReadInt = [&](size_t Offset) { return static_cast<int32_t>(std::stoul(HexString.substr(Offset, 8), nullptr, 16)); };
		OutGuid = FGuid(ReadInt(0), ReadInt(8), ReadInt(16), ReadInt(24));
		return true;
	}

	bool operator==(FGuid Other) const
	{
		return Other.A == A && Other.B == B && Other.C == C && Other.D == D;
	}

	bool operator!=(FGuid Other) const
	{
		return !(*this == Other);
	}

	bool IsValid() const
	{
		return ((A | B | C | D) != 0);
	}

	void Invalidate()
	{
		A = B = C = D = 0;
	}

	friend size_t hash_value(const FGuid& Guid)
	{
		return
			std::hash<int32_t>{}(Guid.A) ^
			std::hash<int32_t>{}(Guid.B) ^
			std::hash<int32_t>{}(Guid.C) ^
			std::hash<int32_t>{}(Guid.D);
	}
};
