module;

#include "parallel_hashmap/phmap.h"

// CPakParser module ownership. No Unreal equivalent.
export module CPakParser.Core:Mappings;

import :ArchiveDeclarations;
import :UObject;
import <string>;

export class Mappings // make it a class instead of a namespace so it can be a friend to other classes
{
public:

	static bool RegisterTypesFromUsmap(std::string Path, phmap::flat_hash_map<std::string, UObjectPtr>& ObjectArray);
};
