#ifndef THERMOSIM_API_JSON_HPP
#define THERMOSIM_API_JSON_HPP

#include <string>
#include <unordered_map>

namespace Json {

using Object = std::unordered_map<std::string, double>;

bool parseObject(
    const std::string& input,
    Object& output,
    std::string& error
);

double getNumber(
    const Object& object,
    const std::string& key,
    double defaultValue
);

std::string escape(const std::string& value);

}

#endif
