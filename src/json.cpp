#include "json.h"
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace wce2d {

const JsonValue* JsonValue::Find(const std::string& key) const {
    if (type_ != TypeObject) return NULL;
    std::map<std::string, JsonValue>::const_iterator it = objectValue_.find(key);
    if (it == objectValue_.end()) return NULL;
    return &it->second;
}

std::string JsonValue::GetStringField(const std::string& key, const std::string& fallback) const {
    const JsonValue* v = Find(key);
    if (v && v->IsString()) return v->GetString();
    return fallback;
}

long JsonValue::GetIntField(const std::string& key, long fallback) const {
    const JsonValue* v = Find(key);
    if (v && v->IsNumber()) return v->GetInt();
    return fallback;
}

JsonValue JsonValue::MakeObject() { JsonValue v; v.type_ = TypeObject; return v; }
JsonValue JsonValue::MakeArray() { JsonValue v; v.type_ = TypeArray; return v; }
JsonValue JsonValue::MakeString(const std::string& s) { JsonValue v; v.type_ = TypeString; v.stringValue_ = s; return v; }
JsonValue JsonValue::MakeBool(bool b) { JsonValue v; v.type_ = TypeBool; v.boolValue_ = b; return v; }
JsonValue JsonValue::MakeNumber(double n) { JsonValue v; v.type_ = TypeNumber; v.numberValue_ = n; return v; }
JsonValue JsonValue::MakeInt(long n) { return MakeNumber(static_cast<double>(n)); }

void JsonValue::SetField(const std::string& key, const JsonValue& value) {
    if (type_ != TypeObject) { type_ = TypeObject; objectValue_.clear(); }
    objectValue_[key] = value;
}

void JsonValue::Push(const JsonValue& value) {
    if (type_ != TypeArray) { type_ = TypeArray; arrayValue_.clear(); }
    arrayValue_.push_back(value);
}

std::string JsonEscape(const std::string& s) {
    std::string out;
    out.reserve(s.size() + 2);
    for (size_t i = 0; i < s.size(); ++i) {
        unsigned char c = static_cast<unsigned char>(s[i]);
        switch (c) {
            case '"': out += "\\\""; break;
            case '\\': out += "\\\\"; break;
            case '\b': out += "\\b"; break;
            case '\f': out += "\\f"; break;
            case '\n': out += "\\n"; break;
            case '\r': out += "\\r"; break;
            case '\t': out += "\\t"; break;
            default:
                if (c < 0x20) {
                    char buf[8];
                    sprintf(buf, "\\u%04x", c);
                    out += buf;
                } else {
                    out += static_cast<char>(c);
                }
        }
    }
    return out;
}

std::string JsonValue::Serialize() const {
    switch (type_) {
        case TypeNull: return "null";
        case TypeBool: return boolValue_ ? "true" : "false";
        case TypeNumber: {
            char buf[32];
            // Integers print without a decimal point.
            if (numberValue_ == static_cast<double>(static_cast<long>(numberValue_)))
                sprintf(buf, "%ld", static_cast<long>(numberValue_));
            else
                sprintf(buf, "%g", numberValue_);
            return std::string(buf);
        }
        case TypeString: return "\"" + JsonEscape(stringValue_) + "\"";
        case TypeArray: {
            std::string out = "[";
            for (size_t i = 0; i < arrayValue_.size(); ++i) {
                if (i) out += ",";
                out += arrayValue_[i].Serialize();
            }
            out += "]";
            return out;
        }
        case TypeObject: {
            std::string out = "{";
            bool first = true;
            for (std::map<std::string, JsonValue>::const_iterator it = objectValue_.begin(); it != objectValue_.end(); ++it) {
                if (!first) out += ",";
                first = false;
                out += "\"" + JsonEscape(it->first) + "\":" + it->second.Serialize();
            }
            out += "}";
            return out;
        }
    }
    return "null";
}

// ---- Parser ----

namespace {

struct Parser {
    const char* p;
    const char* end;

    void SkipWs() {
        while (p < end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) ++p;
    }

    bool Consume(char c) {
        SkipWs();
        if (p < end && *p == c) { ++p; return true; }
        return false;
    }

    bool MatchLiteral(const char* lit) {
        size_t len = strlen(lit);
        if (static_cast<size_t>(end - p) < len) return false;
        if (strncmp(p, lit, len) != 0) return false;
        p += len;
        return true;
    }

    bool ParseValue(JsonValue& out) {
        SkipWs();
        if (p >= end) return false;
        switch (*p) {
            case '{': return ParseObject(out);
            case '[': return ParseArray(out);
            case '"': {
                std::string s;
                if (!ParseString(s)) return false;
                out = JsonValue::MakeString(s);
                return true;
            }
            case 't':
                if (MatchLiteral("true")) { out = JsonValue::MakeBool(true); return true; }
                return false;
            case 'f':
                if (MatchLiteral("false")) { out = JsonValue::MakeBool(false); return true; }
                return false;
            case 'n':
                if (MatchLiteral("null")) { out = JsonValue(); return true; }
                return false;
            default:
                return ParseNumber(out);
        }
    }

    bool ParseObject(JsonValue& out) {
        ++p; // '{'
        out = JsonValue::MakeObject();
        if (Consume('}')) return true;
        while (true) {
            std::string key;
            if (!ParseString(key)) return false;
            if (!Consume(':')) return false;
            JsonValue val;
            if (!ParseValue(val)) return false;
            out.SetField(key, val);
            if (Consume(',')) continue;
            if (Consume('}')) return true;
            return false;
        }
    }

    bool ParseArray(JsonValue& out) {
        ++p; // '['
        out = JsonValue::MakeArray();
        if (Consume(']')) return true;
        while (true) {
            JsonValue val;
            if (!ParseValue(val)) return false;
            out.Push(val);
            if (Consume(',')) continue;
            if (Consume(']')) return true;
            return false;
        }
    }

    bool ParseString(std::string& out) {
        SkipWs();
        if (p >= end || *p != '"') return false;
        ++p;
        out.clear();
        while (p < end) {
            char c = *p++;
            if (c == '"') return true;
            if (c == '\\') {
                if (p >= end) return false;
                char e = *p++;
                switch (e) {
                    case '"': out += '"'; break;
                    case '\\': out += '\\'; break;
                    case '/': out += '/'; break;
                    case 'b': out += '\b'; break;
                    case 'f': out += '\f'; break;
                    case 'n': out += '\n'; break;
                    case 'r': out += '\r'; break;
                    case 't': out += '\t'; break;
                    case 'u': {
                        if (end - p < 4) return false;
                        unsigned code = 0;
                        for (int i = 0; i < 4; ++i) {
                            char h = *p++;
                            code <<= 4;
                            if (h >= '0' && h <= '9') code += static_cast<unsigned>(h - '0');
                            else if (h >= 'a' && h <= 'f') code += static_cast<unsigned>(h - 'a' + 10);
                            else if (h >= 'A' && h <= 'F') code += static_cast<unsigned>(h - 'A' + 10);
                            else return false;
                        }
                        // Encode as UTF-8 (BMP only; surrogate pairs not combined).
                        if (code < 0x80) {
                            out += static_cast<char>(code);
                        } else if (code < 0x800) {
                            out += static_cast<char>(0xC0 | (code >> 6));
                            out += static_cast<char>(0x80 | (code & 0x3F));
                        } else {
                            out += static_cast<char>(0xE0 | (code >> 12));
                            out += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
                            out += static_cast<char>(0x80 | (code & 0x3F));
                        }
                        break;
                    }
                    default: return false;
                }
            } else {
                out += c;
            }
        }
        return false;
    }

    bool ParseNumber(JsonValue& out) {
        SkipWs();
        const char* start = p;
        if (p < end && (*p == '-' || *p == '+')) ++p;
        bool any = false;
        while (p < end && (isdigit(static_cast<unsigned char>(*p)) || *p == '.' ||
                           *p == 'e' || *p == 'E' || *p == '-' || *p == '+')) {
            ++p;
            any = true;
        }
        if (!any) return false;
        std::string num(start, p);
        out = JsonValue::MakeNumber(strtod(num.c_str(), NULL));
        return true;
    }
};

} // anonymous namespace

bool ParseJson(const std::string& text, JsonValue& out) {
    Parser parser;
    parser.p = text.c_str();
    parser.end = text.c_str() + text.size();
    if (!parser.ParseValue(out)) return false;
    parser.SkipWs();
    return parser.p == parser.end;
}

} // namespace wce2d
