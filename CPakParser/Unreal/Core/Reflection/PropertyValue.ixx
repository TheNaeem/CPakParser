export module CPakParser.Reflection.PropertyValue;

export import <optional>;
// CPakParser uses C++ type information to check output storage. No Unreal equivalent.
import <memory>;
import <type_traits>;
import <typeinfo>;
import <utility>;
import <vector>;

import CPakParser.Core.TObjectPtr;

export enum class EPropertyType : uint8_t
{
	ByteProperty,
	BoolProperty,
	IntProperty,
	FloatProperty,
	ObjectProperty,
	NameProperty,
	DelegateProperty,
	DoubleProperty,
	ArrayProperty,
	StructProperty,
	StrProperty,
	TextProperty,
	InterfaceProperty,
	MulticastDelegateProperty,
	WeakObjectProperty,
	LazyObjectProperty,
	AssetObjectProperty,
	SoftObjectProperty,
	UInt64Property,
	UInt32Property,
	UInt16Property,
	Int64Property,
	Int16Property,
	Int8Property,
	MapProperty,
	SetProperty,
	EnumProperty,
	FieldPathProperty,
	OptionalProperty,

	Unknown = 0xFF
};

// CPakParser describes the requested C++ type independently of the wire type. No Unreal equivalent.
export class IPropValue;

export struct FPropertyValueType
{
	const std::type_info& CppType;
	EPropertyType Kind = EPropertyType::Unknown;
	bool (*Insert)(void*, const IPropValue&, const IPropValue*) = nullptr;
	bool (*PlaceObject)(void*, const void*) = nullptr;

	template <typename T>
	bool Is() const
	{
		return CppType == typeid(T);
	}

	template <typename T>
	bool Copy(void* OutBuffer, const T& Value) const
	{
		if (!Is<T>())
			return false;

		*static_cast<T*>(OutBuffer) = Value;
		return true;
	}

	template <typename T>
	static const FPropertyValueType& Get();
};

// CPakParser exposes a natively serialized struct as raw memory. No Unreal equivalent.
export struct FNativeStructView
{
	const void* Data = nullptr;
	size_t Size = 0;
	const std::type_info* CppType = nullptr;
	bool bPlainData = false; // Holds no strings, containers or pointers that own memory
};

export class IPropValue
{
public:

	virtual ~IPropValue() = default;
	// CPakParser reports the stored type to callers that cannot name a C++ type. No Unreal equivalent.
	virtual EPropertyType GetType() const = 0;
	virtual FNativeStructView GetNativeStruct() const { return {}; }
	virtual bool IsAcceptableType(const FPropertyValueType& Type) const = 0;
	virtual bool PlaceValue(const FPropertyValueType& Type, void* OutBuffer) const = 0;

	template <typename T>
	std::optional<T> TryGetValue() const
	{
		static_assert(!std::is_const_v<T> && !std::is_volatile_v<T>);
		const auto& Type = FPropertyValueType::Get<T>();
		if (!IsAcceptableType(Type))
			return std::nullopt;

		std::optional<T> Value(std::in_place);
		if (!PlaceValue(Type, std::addressof(*Value)))
			return std::nullopt;

		return Value;
	}
};

// CPakParser constructs typed container elements before inserting them. No Unreal equivalent.
template <typename T>
inline constexpr EPropertyType PropertyValueContainer = EPropertyType::Unknown;

template <typename T, typename Alloc>
inline constexpr EPropertyType PropertyValueContainer<std::vector<T, Alloc>> = EPropertyType::ArrayProperty;

template <typename T>
inline constexpr EPropertyType PropertyValueContainer<std::optional<T>> = EPropertyType::OptionalProperty;

template <typename T>
	requires requires(T Container, typename T::key_type Key, typename T::mapped_type Value)
	{
		Container.insert_or_assign(std::move(Key), std::move(Value));
	}
inline constexpr EPropertyType PropertyValueContainer<T> = EPropertyType::MapProperty;

template <typename T>
	requires (!requires { typename T::mapped_type; }) &&
		requires(T Container, typename T::key_type Key) { Container.insert(std::move(Key)); }
inline constexpr EPropertyType PropertyValueContainer<T> = EPropertyType::SetProperty;

template <typename T>
bool InsertPropertyValue(void* OutBuffer, const IPropValue& First, const IPropValue* Second)
{
	auto& Out = *static_cast<T*>(OutBuffer);
	if constexpr (PropertyValueContainer<T> == EPropertyType::MapProperty)
	{
		auto Key = First.TryGetValue<typename T::key_type>();
		auto Value = Second->TryGetValue<typename T::mapped_type>();
		if (!Key || !Value)
			return false;

		Out.insert_or_assign(std::move(*Key), std::move(*Value));
	}
	else
	{
		auto Value = First.TryGetValue<typename T::value_type>();
		if (!Value)
			return false;

		if constexpr (PropertyValueContainer<T> == EPropertyType::ArrayProperty)
			Out.push_back(std::move(*Value));
		else if constexpr (PropertyValueContainer<T> == EPropertyType::SetProperty)
			Out.insert(std::move(*Value));
		else
			Out.emplace(std::move(*Value));
	}
	return true;
}

// Runtime/CoreUObject/Public/UObject/ObjectPtr.h: type-checked object pointer casts.
template <typename T>
struct TPropertyObjectPtr {};

template <typename T>
struct TPropertyObjectPtr<TObjectPtr<T>>
{
	using ObjectType = T;
};

template <typename T>
const FPropertyValueType& FPropertyValueType::Get()
{
	static const FPropertyValueType Type = []
	{
		if constexpr (PropertyValueContainer<T> != EPropertyType::Unknown)
			return FPropertyValueType{ typeid(T), PropertyValueContainer<T>, InsertPropertyValue<T> };
		else if constexpr (requires { typename TPropertyObjectPtr<T>::ObjectType::PropertyObjectBase; })
		{
			using Base = typename TPropertyObjectPtr<T>::ObjectType::PropertyObjectBase;
			return FPropertyValueType{ typeid(T), EPropertyType::ObjectProperty, nullptr,
				[](void* OutBuffer, const void* Source)
				{
					const auto& Object = *static_cast<const TObjectPtr<Base>*>(Source);
					auto Value = static_cast<T>(Object);
					if (Object && !Value)
						return false;

					// CPakParser hands out pointers that keep the package alive. No Unreal equivalent.
					if (OutBuffer)
						*static_cast<T*>(OutBuffer) = Base::Retain(Value);
					return true;
				} };
		}
		else
		{
			return FPropertyValueType{ typeid(T) };
		}
	}();
	return Type;
}
