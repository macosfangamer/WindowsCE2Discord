#pragma once
#include <string>
#include <vector>
#include <map>

namespace wce2d {

// Minimal JSON value + parser. Supports objects, arrays, strings (with \u
// escapes), numbers, booleans and null. Enough for the Discord Gateway
// payloads, with no third-party dependencies (important on CE toolchains).
class JsonValue {
public:
    enum Type { TypeNull, TypeBool, TypeNumber, TypeString, TypeArray, TypeObject };

    JsonValue() : type_(TypeNull), boolValue_(false), numberValue_(0.0) {}

    Type GetType() const { return type_; }
    bool IsNull() const { return type_ == TypeNull; }
    bool IsBool() const { return type_ == TypeBool; }
    bool IsNumber() const { return type_ == TypeNumber; }
    bool IsString() const { return type_ == TypeString; }
    bool IsArray() const { return type_ == TypeArray; }
    bool IsObject() const { return type_ == TypeObject; }

    bool GetBool() const { return boolValue_; }
    double GetNumber() const { return numberValue_; }
    long GetInt() const { return static_cast<long>(numberValue_); }
    const std::string& GetString() const { return stringValue_; }
    const std::vector<JsonValue>& GetArray() const { return arrayValue_; }
    const std::map<std::string, JsonValue>& GetObject() const { return objectValue_; }

    // Returns NULL if this is not an object or the key is missing.
    const JsonValue* Find(const std::string& key) const;
    // Returns the fallback if the field is missing or not a string.
    std::string GetStringField(const std::string& key, const std::string& fallback = "") const;
    // Returns the fallback if the field is missing or not a number.
    long GetIntField(const std::string& key, long fallback = 0) const;

    // Builders (used for outgoing payloads).
    static JsonValue MakeObject();
    static JsonValue MakeArray();
    static JsonValue MakeString(const std::string& s);
    static JsonValue MakeBool(bool b);
    static JsonValue MakeNumber(double n);
    static JsonValue MakeInt(long n);
    void SetField(const std::string& key, const JsonValue& value);
    void Push(const JsonValue& value);

    std::string Serialize() const;

private:
    Type type_;
    bool boolValue_;
    double numberValue_;
    std::string stringValue_;
    std::vector<JsonValue> arrayValue_;
    std::map<std::string, JsonValue> objectValue_;
};

// Parses a JSON document. Returns false on error.
bool ParseJson(const std::string& text, JsonValue& out);

// Escapes a string for inclusion in JSON output.
std::string JsonEscape(const std::string& s);

} // namespace wce2d
