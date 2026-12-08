// Minimal JSON reader/writer (non real-time: used for the persisted state S and tests).
#pragma once

#include <cstdint>
#include <map>
#include <memory>
#include <string>
#include <vector>

namespace alt::json {

struct Value {
  enum class Type { Null, Bool, Number, String, Array, Object } type = Type::Null;
  bool b = false;
  double num = 0;
  std::string str;  // UTF-8
  std::vector<Value> arr;
  std::vector<std::pair<std::string, Value>> obj;  // insertion order preserved

  bool isNull() const { return type == Type::Null; }
  bool isNumber() const { return type == Type::Number; }
  bool isString() const { return type == Type::String; }
  bool isBool() const { return type == Type::Bool; }
  bool isArray() const { return type == Type::Array; }
  bool isObject() const { return type == Type::Object; }

  const Value* find(const std::string& k) const {
    for (auto& [key, v] : obj) if (key == k) return &v;
    return nullptr;
  }
  const Value& operator[](const std::string& k) const {
    static const Value null;
    const Value* v = find(k);
    return v ? *v : null;
  }
  const Value& operator[](size_t i) const { return arr.at(i); }
  size_t size() const { return isArray() ? arr.size() : obj.size(); }
};

// Throws std::runtime_error on malformed input.
Value parse(const std::string& text);
std::string stringify(const Value& v);

// UTF-8 <-> UTF-16 helpers (seeds are hashed on UTF-16 code units).
std::u16string utf8ToUtf16(const std::string& s);
std::string utf16ToUtf8(const std::u16string& s);

}  // namespace alt::json
