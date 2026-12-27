#include "plsutil.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "goutil.h"

namespace poryscript {

static int unhex(char c);
static int getu4(const std::string& s, int offset);
static std::string jsonNumberError(const json11::Json& json, const std::string& type);

std::string stringsTrimSpace(const std::string& s)
{
    static const std::string space = " \t\n\v\f\r";
    return stringsTrimLeft(stringsTrimRight(s, space), space);
}

std::vector<std::string> bufioScanLines(const std::string& s)
{
    constexpr std::string::size_type maxScanTokenSize = 64 * 1024;
    std::vector<std::string> lines;
    std::string::size_type start = 0;
    while (start < s.size()) {
        std::string::size_type end = s.find('\n', start);
        if (end == std::string::npos) {
            end = s.size();
        }
        if (end - start >= maxScanTokenSize) {
            break;
        }
        std::string line = s.substr(start, end - start);
        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }
        lines.push_back(line);
        start = end + 1;
    }
    return lines;
}

std::string urlQueryUnescape(const std::string& s)
{
    std::string t;
    for (int i = 0; i < int(s.size()); i++) {
        if (s[i] == '%') {
            if (i + 2 >= int(s.size()) || unhex(s[i + 1]) == -1 || unhex(s[i + 2]) == -1) {
                return "";
            }
            t += char(unhex(s[i + 1]) * 16 + unhex(s[i + 2]));
            i += 2;
        } else if (s[i] == '+') {
            t += ' ';
        } else {
            t += s[i];
        }
    }
    return t;
}

// Returns -1 for a character that isn't a hexadecimal digit.
static int unhex(char c)
{
    if ('0' <= c && c <= '9') {
        return c - '0';
    } else if ('a' <= c && c <= 'f') {
        return c - 'a' + 10;
    } else if ('A' <= c && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool regexpIsWord(char c)
{
    return (c >= '0' && c <= '9') || (c >= 'A' && c <= 'Z') || c == '_' || (c >= 'a' && c <= 'z');
}

void regexpSkipWord(const std::string& s, int& index)
{
    while (index < int(s.size()) && regexpIsWord(s[index])) {
        index++;
    }
}

void regexpSkipSpace(const std::string& s, int& index)
{
    while (index < int(s.size()) && (s[index] == ' ' || s[index] == '\t' || s[index] == '\n' || s[index] == '\f' || s[index] == '\r')) {
        index++;
    }
}

std::tuple<json11::Json, std::string> jsonParse(const std::string& data)
{
    std::string sb;
    int size = 0;
    for (int i = 0; i < int(data.size()); i += size) {
        if (data[i] != '\\') {
            char32_t ch = 0;
            std::tie(ch, size) = utf8DecodeRuneInString(data, i);
            utf8AppendRune(sb, ch);
            continue;
        }
        int r = getu4(data, i);
        int r2 = getu4(data, i + 6);
        if (0xD800 <= r && r <= 0xDBFF && 0xDC00 <= r2 && r2 <= 0xDFFF) {
            size = 12;
            sb += data.substr(i, size);
        } else if (0xD800 <= r && r <= 0xDFFF) {
            size = 6;
            utf8AppendRune(sb, utf8RuneError);
        } else {
            size = 2;
            sb += data.substr(i, size);
        }
    }
    std::string err;
    json11::Json json = json11::Json::parse(sb, err);
    return {json, err};
}

// getu4 matches encoding/json's: it returns the code of the \uXXXX escape at an
// offset of s, or -1 if there is none.
static int getu4(const std::string& s, int offset)
{
    if (int(s.size()) < offset + 6 || s[offset] != '\\' || s[offset + 1] != 'u') {
        return -1;
    }
    int r = 0;
    for (int i = offset + 2; i < offset + 6; i++) {
        int c = unhex(s[i]);
        if (c == -1) {
            return -1;
        }
        r = r * 16 + c;
    }
    return r;
}

std::string jsonMarshal(const json11::Json& json)
{
    std::string data = json.dump();
    std::string sb;
    int size = 0;
    for (int i = 0; i < int(data.size()); i += size) {
        char32_t ch = 0;
        std::tie(ch, size) = utf8DecodeRuneInString(data, i);
        utf8AppendRune(sb, ch);
    }
    return sb;
}

void jsonSetOmitEmpty(json11::Json::object& object, const std::string& key, const json11::Json& value)
{
    bool empty = false;
    switch (value.type()) {
    case json11::Json::NUL:
        empty = true;
        break;
    case json11::Json::NUMBER:
        empty = value.number_value() == 0;
        break;
    case json11::Json::BOOL:
        empty = !value.bool_value();
        break;
    case json11::Json::STRING:
        empty = value.string_value().empty();
        break;
    case json11::Json::ARRAY:
        empty = value.array_items().empty();
        break;
    case json11::Json::OBJECT:
        empty = value.object_items().empty();
        break;
    }
    if (!empty) {
        object[key] = value;
    }
}

std::string jsonUnmarshalTypeError(const json11::Json& json, const std::string& type)
{
    std::string value;
    switch (json.type()) {
    case json11::Json::NUL:
        value = "null";
        break;
    case json11::Json::NUMBER:
        value = "number";
        break;
    case json11::Json::BOOL:
        value = "bool";
        break;
    case json11::Json::STRING:
        value = "string";
        break;
    case json11::Json::ARRAY:
        value = "array";
        break;
    case json11::Json::OBJECT:
        value = "object";
        break;
    }
    return fmtSprintf("json: cannot unmarshal %s into Go value of type %s", value.c_str(), type.c_str());
}

std::tuple<std::string, std::string> jsonUnmarshalString(const json11::Json& json, const std::string& type)
{
    std::string err;
    if (!json.is_null() && !json.is_string()) {
        err = jsonUnmarshalTypeError(json, type);
    }
    return {json.string_value(), err};
}

std::tuple<int, std::string> jsonUnmarshalInt(const json11::Json& json, const std::string& type)
{
    if (!json.is_null() && !json.is_number()) {
        return {0, jsonUnmarshalTypeError(json, type)};
    }
    double number = json.number_value();
    // As doubles, the largest int64_t and the number after it are the same.
    if (number != std::floor(number) || std::abs(number) > std::ldexp(1.0, 63)) {
        return {0, jsonNumberError(json, type)};
    }
    number = std::max<double>(number, std::numeric_limits<int>::min());
    number = std::min<double>(number, std::numeric_limits<int>::max());
    return {int(number), ""};
}

std::tuple<uint64_t, std::string> jsonUnmarshalUint(const json11::Json& json, const std::string& type)
{
    if (!json.is_null() && !json.is_number()) {
        return {0, jsonUnmarshalTypeError(json, type)};
    }
    double number = json.number_value();
    // As doubles, the largest uint64_t and the number after it are the same.
    if (number != std::floor(number) || number < 0 || number > std::ldexp(1.0, 64)) {
        return {0, jsonNumberError(json, type)};
    }
    if (number == std::ldexp(1.0, 64)) {
        return {std::numeric_limits<uint64_t>::max(), ""};
    }
    return {uint64_t(number), ""};
}

std::tuple<std::vector<std::string>, std::string> jsonUnmarshalStringSlice(const json11::Json& json, const std::string& type)
{
    std::vector<std::string> values;
    std::string err;
    if (!json.is_null() && !json.is_array()) {
        err = jsonUnmarshalTypeError(json, type);
    }
    for (const json11::Json& item : json.array_items()) {
        auto [value, itemErr] = jsonUnmarshalString(item, type.substr(2));
        if (err.empty()) {
            err = itemErr;
        }
        values.push_back(value);
    }
    return {values, err};
}

// jsonNumberError is jsonUnmarshalTypeError for a number that a Go integer can't
// hold. Go writes the number as the input does.
static std::string jsonNumberError(const json11::Json& json, const std::string& type)
{
    return fmtSprintf("json: cannot unmarshal number %s into Go value of type %s", json.dump().c_str(), type.c_str());
}

jsonStructDecoder::jsonStructDecoder(const json11::Json& json, const std::string& type, std::string& err)
    : json(json), structName(type.substr(stringsIndex(type, ".") + 1)), err(err)
{
    if (!json.is_null() && !json.is_object() && err.empty()) {
        err = jsonUnmarshalTypeError(json, type);
    }
}

std::string jsonStructDecoder::String(const std::string& name, const std::string& type)
{
    auto [value, fieldErr] = jsonUnmarshalString(jsonField(json, name), type);
    addError(name, fieldErr);
    return value;
}

bool jsonStructDecoder::Bool(const std::string& name)
{
    json11::Json value = jsonField(json, name);
    if (!value.is_null() && !value.is_bool()) {
        addError(name, jsonUnmarshalTypeError(value, "bool"));
    }
    return value.bool_value();
}

int jsonStructDecoder::Int(const std::string& name, const std::string& type)
{
    auto [value, fieldErr] = jsonUnmarshalInt(jsonField(json, name), type);
    addError(name, fieldErr);
    return value;
}

uint64_t jsonStructDecoder::Uint(const std::string& name, const std::string& type)
{
    auto [value, fieldErr] = jsonUnmarshalUint(jsonField(json, name), type);
    addError(name, fieldErr);
    return value;
}

json11::Json jsonStructDecoder::Interface(const std::string& name)
{
    return jsonField(json, name);
}

std::optional<json11::Json> jsonStructDecoder::RawMessage(const std::string& name)
{
    std::string key = jsonFieldKey(json, name);
    if (json.object_items().count(key) == 0) {
        return std::nullopt;
    }
    return json[key];
}

std::vector<json11::Json> jsonStructDecoder::Array(const std::string& name, const std::string& type)
{
    json11::Json value = jsonField(json, name);
    if (!value.is_null() && !value.is_array()) {
        addError(name, jsonUnmarshalTypeError(value, type));
    }
    return value.array_items();
}

std::vector<std::string> jsonStructDecoder::StringSlice(const std::string& name, const std::string& type)
{
    auto [values, fieldErr] = jsonUnmarshalStringSlice(jsonField(json, name), type);
    addError(name, fieldErr);
    return values;
}

std::vector<int> jsonStructDecoder::IntSlice(const std::string& name, const std::string& type)
{
    std::vector<int> values;
    for (const json11::Json& item : Array(name, type)) {
        auto [value, fieldErr] = jsonUnmarshalInt(item, type.substr(2));
        addError(name, fieldErr);
        values.push_back(value);
    }
    return values;
}

jsonStructDecoder jsonStructDecoder::Anonymous(const std::string& name)
{
    json11::Json value = jsonField(json, name);
    if (!value.is_null() && !value.is_object()) {
        addError(name, jsonUnmarshalTypeError(value, "struct { ... }"));
    }
    jsonStructDecoder decoder(value, "", err);
    decoder.path = path + name + ".";
    return decoder;
}

void jsonStructDecoder::addError(const std::string& name, std::string fieldErr)
{
    if (fieldErr.empty() || !err.empty()) {
        return;
    }
    // The error is about the value itself, or about a field of a struct inside it.
    const std::string valuePrefix = " into Go value of type ";
    const std::string fieldPrefix = " into Go struct field ";
    if (int i = stringsIndex(fieldErr, valuePrefix); i != -1) {
        fieldErr.replace(i, valuePrefix.size(), fieldPrefix + structName + "." + path + name + " of type ");
    } else if (int j = stringsIndex(fieldErr, fieldPrefix); j != -1) {
        fieldErr.insert(fieldErr.find('.', j) + 1, path + name + ".");
    }
    err = fieldErr;
}

}  // namespace poryscript
