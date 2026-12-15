module;

#include "parallel_hashmap/phmap.h"

export module CPakParser.Reflection.Mappings;

import CPakParser.Core;
import CPakParser.Map;
import <string>;

export extern "C++"
{
class Mappings // make it a class instead of a namespace so it can be a friend to other classes
{
public:

	static bool RegisterTypesFromUsmap(std::string Path, TMap<std::string, UObjectPtr>& ObjectArray);
};
}
