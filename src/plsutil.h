#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "goutil.h"

namespace poryscript {

// Matches Go's strings.TrimSpace, except that it only trims ASCII whitespace.
std::string stringsTrimSpace(const std::string& s);

// Matches the lines that Go's bufio.Scanner gives for a strings.Reader of s, without
// their line endings. As in Go, a line of 65,536 bytes or more, counting its '\r', ends
// the scan: neither it nor any line after it is returned.
std::vector<std::string> bufioScanLines(const std::string& s);

// Matches the string that Go's url.QueryUnescape returns, which is empty if s has a '%'
// without two hexadecimal digits after it. The error is left out, because pls ignores it.
std::string urlQueryUnescape(const std::string& s);

// Matches Go's \w, which is ASCII only. std::regex's depends on the locale.
bool regexpIsWord(char c);

// Moves index past what \w* matches there.
void regexpSkipWord(const std::string& s, int& index);

// Moves index past what \s* matches there. As in Go, that is a space, \t, \n, \f or \r,
// but not \v, which std::regex includes.
void regexpSkipSpace(const std::string& s, int& index);

// The functions below match Go's json.Marshal and json.Unmarshal closely, error
// texts included, because the server sends those texts to the editor.

// Matches the first step of Go's json.Unmarshal(data, v): it checks the syntax. The
// FromJson functions do the rest. As in Go, invalid UTF-8 and lone surrogate escapes
// in strings become U+FFFD. The error text is json11's.
std::tuple<json11::Json, std::string> jsonParse(const std::string& data);

// Matches Go's json.Marshal, invalid UTF-8 in strings included, except that keys are
// sorted, there are spaces after ':' and ',', and '<', '>' and '&' are not escaped.
std::string jsonMarshal(const json11::Json& json);

// Sets object[key], unless value is one that Go's omitempty leaves out: false, 0, an
// empty string, slice or map, or nil. Never use it for a struct, a pointer to one or
// an interface{}, which Go doesn't leave out for being empty.
void jsonSetOmitEmpty(json11::Json::object& object, const std::string& key, const json11::Json& value);

// Converts a pointer, slice or map that can be nil, which Go writes as null.
template <typename T>
json11::Json jsonNullable(const std::optional<T>& value)
{
    return value.has_value() ? json11::Json(*value) : json11::Json();
}

// Matches the text of the *json.UnmarshalTypeError that Go gives for a json that a
// value of the Go type named type can't hold.
std::string jsonUnmarshalTypeError(const json11::Json& json, const std::string& type);

// Match Go's json.Unmarshal into a string, int or uint64, or into a type based on one,
// which type names for the error text. An int that doesn't fit in C++'s but would in
// Go's becomes the nearest int. A uint64_t above 2^53 is rounded, because json11
// stores a double.
std::tuple<std::string, std::string> jsonUnmarshalString(const json11::Json& json, const std::string& type = "string");
std::tuple<int, std::string> jsonUnmarshalInt(const json11::Json& json, const std::string& type = "int");
std::tuple<uint64_t, std::string> jsonUnmarshalUint(const json11::Json& json, const std::string& type = "uint64");

// Matches Go's json.Unmarshal into a nil slice, except that it stays empty for null. As
// in Go, an element with an error doesn't end the slice: every element is returned, that
// one as far as it could be decoded, together with the first error.
template <typename T>
std::tuple<std::vector<T>, std::string> jsonUnmarshalSlice(const json11::Json& json, const std::string& type, std::tuple<T, std::string> (*fromJson)(const json11::Json&))
{
    std::vector<T> values;
    std::string err;
    if (!json.is_null() && !json.is_array()) {
        err = jsonUnmarshalTypeError(json, type);
    }
    for (const json11::Json& item : json.array_items()) {
        auto [value, itemErr] = fromJson(item);
        if (err.empty()) {
            err = itemErr;
        }
        values.push_back(value);
    }
    return {values, err};
}

// Is jsonUnmarshalSlice for a slice of strings, or of a type based on string.
std::tuple<std::vector<std::string>, std::string> jsonUnmarshalStringSlice(const json11::Json& json, const std::string& type = "[]string");

// Matches Go's json.Unmarshal into a struct, one field at a time. Each method returns
// the value for the field tagged name, or the zero value if the key is missing or
// null, or if there is an error. Only the first error is kept, as in Go, but in the
// order of the calls, not of the keys in the input. The type arguments are the Go
// types that the error texts name.
struct jsonStructDecoder {
    json11::Json json;
    std::string structName;  // empty for an unnamed struct type
    std::string path;        // the fields that lead to an unnamed struct, each with a '.'
    std::string& err;

    jsonStructDecoder(const json11::Json& json, const std::string& type, std::string& err);

    std::string String(const std::string& name, const std::string& type = "string");

    bool Bool(const std::string& name);

    int Int(const std::string& name, const std::string& type = "int");

    uint64_t Uint(const std::string& name, const std::string& type = "uint");

    json11::Json Interface(const std::string& name);

    // As in Go, a null is kept and only a missing key gives nil.
    std::optional<json11::Json> RawMessage(const std::string& name);

    std::vector<json11::Json> Array(const std::string& name, const std::string& type);

    std::vector<std::string> StringSlice(const std::string& name, const std::string& type = "[]string");

    std::vector<int> IntSlice(const std::string& name, const std::string& type = "[]int");

    // Returns a decoder for a field whose struct type has no name. Its json is null if
    // the field's is.
    jsonStructDecoder Anonymous(const std::string& name);

    // Records an error from a field's value, if there is one, as Go does: with the name
    // of the struct and the path to the field.
    void addError(const std::string& name, std::string fieldErr);

    template <typename T>
    T Struct(const std::string& name, std::tuple<T, std::string> (*fromJson)(const json11::Json&))
    {
        auto [value, fieldErr] = fromJson(jsonField(json, name));
        addError(name, fieldErr);
        return value;
    }

    template <typename T>
    std::optional<T> Pointer(const std::string& name, std::tuple<T, std::string> (*fromJson)(const json11::Json&))
    {
        if (jsonField(json, name).is_null()) {
            return std::nullopt;
        }
        return Struct(name, fromJson);
    }

    template <typename T>
    std::vector<T> Slice(const std::string& name, const std::string& type, std::tuple<T, std::string> (*fromJson)(const json11::Json&))
    {
        auto [values, fieldErr] = jsonUnmarshalSlice(jsonField(json, name), type, fromJson);
        addError(name, fieldErr);
        return values;
    }
};

}  // namespace poryscript
