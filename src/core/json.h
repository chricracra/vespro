// Lettore JSON minimo (per i file glTF): valori in un albero, nessuna dipendenza.
#pragma once
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>
#include <vector>

struct Json {
    enum Type { NUL, BOOL, NUMBER, STRING, ARRAY, OBJECT };
    Type type = NUL;
    double number = 0;
    std::string text;
    std::vector<Json> items;
    std::map<std::string, Json> fields;

    const Json& operator[](const char* key) const {
        static const Json none;
        const auto it = fields.find(key);
        return it == fields.end() ? none : it->second;
    }
    const Json& at(size_t i) const {
        static const Json none;
        return i < items.size() ? items[i] : none;
    }
    bool has(const char* key) const { return fields.count(key) > 0; }
    size_t size() const { return items.size(); }
    int asInt(int fallback = 0) const { return type == NUMBER ? (int)number : fallback; }
    float asFloat(float fallback = 0) const { return type == NUMBER ? (float)number : fallback; }

    // Falso se il testo non e JSON valido.
    static bool parse(const char* begin, const char* end, Json& out) {
        const char* c = begin;
        return value(c, end, out, 0);
    }

private:
    static void space(const char*& c, const char* end) {
        while (c < end && (*c == ' ' || *c == '\n' || *c == '\r' || *c == '\t')) c++;
    }
    static bool string(const char*& c, const char* end, std::string& out) {
        if (c >= end || *c != '"') return false;
        for (c++; c < end && *c != '"'; c++) {
            if (*c == '\\' && c + 1 < end) {
                c++;
                if (*c == 'n') out += '\n';
                else if (*c == 't') out += '\t';
                else if (*c == 'u') c += 4, out += '?';   // i nomi che interessano sono ASCII
                else out += *c;
            } else out += *c;
        }
        if (c >= end) return false;
        c++;
        return true;
    }
    static bool value(const char*& c, const char* end, Json& out, int depth) {
        space(c, end);
        if (c >= end || depth > 64) return false;
        if (*c == '{') {
            out.type = OBJECT;
            for (c++;;) {
                space(c, end);
                if (c < end && *c == '}') return c++, true;
                std::string key;
                if (!string(c, end, key)) return false;
                space(c, end);
                if (c >= end || *c++ != ':') return false;
                if (!value(c, end, out.fields[key], depth + 1)) return false;
                space(c, end);
                if (c < end && *c == ',') c++;
            }
        }
        if (*c == '[') {
            out.type = ARRAY;
            for (c++;;) {
                space(c, end);
                if (c < end && *c == ']') return c++, true;
                out.items.emplace_back();
                if (!value(c, end, out.items.back(), depth + 1)) return false;
                space(c, end);
                if (c < end && *c == ',') c++;
            }
        }
        if (*c == '"') {
            out.type = STRING;
            return string(c, end, out.text);
        }
        if (end - c >= 4 && !std::strncmp(c, "true", 4)) return out.type = BOOL, out.number = 1, c += 4, true;
        if (end - c >= 5 && !std::strncmp(c, "false", 5)) return out.type = BOOL, out.number = 0, c += 5, true;
        if (end - c >= 4 && !std::strncmp(c, "null", 4)) return out.type = NUL, c += 4, true;
        char* stop = nullptr;
        out.type = NUMBER;
        out.number = std::strtod(c, &stop);
        if (stop == c || stop > end) return false;
        c = stop;
        return true;
    }
};
