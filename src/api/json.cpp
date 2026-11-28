#include "api/json.hpp"

#include <cctype>
#include <cstdlib>
#include <cmath>

namespace Json {

namespace {

void skipWhitespace(
    const std::string& input,
    std::size_t& position
) {
    while (position < input.size() &&
           std::isspace(
               static_cast<unsigned char>(input[position])
           )) {
        ++position;
    }
}

bool parseString(
    const std::string& input,
    std::size_t& position,
    std::string& output
) {
    if (position >= input.size() || input[position] != '"') {
        return false;
    }

    ++position;
    output.clear();

    while (position < input.size()) {
        char c = input[position++];

        if (c == '"') {
            return true;
        }

        if (c == '\\') {
            if (position >= input.size()) {
                return false;
            }

            char escaped = input[position++];

            switch (escaped) {
                case '"': output += '"'; break;
                case '\\': output += '\\'; break;
                case '/': output += '/'; break;
                case 'n': output += '\n'; break;
                case 'r': output += '\r'; break;
                case 't': output += '\t'; break;
                default: return false;
            }
        } else {
            output += c;
        }
    }

    return false;
}

bool parseNumber(
    const std::string& input,
    std::size_t& position,
    double& output
) {
    const char* start = input.c_str() + position;
    char* end = nullptr;

    output = std::strtod(start, &end);

    if (end == start || !std::isfinite(output)) {
        return false;
    }

    position += static_cast<std::size_t>(end - start);

    return true;
}

}

bool parseObject(
    const std::string& input,
    Object& output,
    std::string& error
) {
    output.clear();
    error.clear();

    std::size_t position = 0;

    skipWhitespace(input, position);

    if (position >= input.size() || input[position] != '{') {
        error = "JSON request must be an object.";
        return false;
    }

    ++position;

    skipWhitespace(input, position);

    if (position < input.size() && input[position] == '}') {
        ++position;
        skipWhitespace(input, position);

        if (position != input.size()) {
            error = "Unexpected characters after JSON object.";
            return false;
        }

        return true;
    }

    while (position < input.size()) {
        std::string key;

        if (!parseString(input, position, key)) {
            error = "Invalid JSON property name.";
            return false;
        }

        skipWhitespace(input, position);

        if (position >= input.size() || input[position] != ':') {
            error = "Missing colon after JSON property.";
            return false;
        }

        ++position;

        skipWhitespace(input, position);

        double value = 0.0;

        if (!parseNumber(input, position, value)) {
            error = "Property '" + key +
                    "' must contain a finite number.";
            return false;
        }

        if (!output.emplace(key, value).second) {
            error = "Duplicate JSON property: " + key;
            return false;
        }

        skipWhitespace(input, position);

        if (position >= input.size()) {
            break;
        }

        if (input[position] == '}') {
            ++position;
            skipWhitespace(input, position);

            if (position != input.size()) {
                error = "Unexpected characters after JSON object.";
                return false;
            }

            return true;
        }

        if (input[position] != ',') {
            error = "Expected comma between JSON properties.";
            return false;
        }

        ++position;
        skipWhitespace(input, position);
    }

    error = "Incomplete JSON object.";
    return false;
}

double getNumber(
    const Object& object,
    const std::string& key,
    double defaultValue
) {
    const auto found = object.find(key);

    if (found == object.end()) {
        return defaultValue;
    }

    return found->second;
}

std::string escape(const std::string& value) {
    std::string result;

    for (char c : value) {
        switch (c) {
            case '"': result += "\\\""; break;
            case '\\': result += "\\\\"; break;
            case '\n': result += "\\n"; break;
            case '\r': result += "\\r"; break;
            case '\t': result += "\\t"; break;
            default: result += c; break;
        }
    }

    return result;
}

}
