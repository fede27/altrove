#include "state.h"

#include <algorithm>
#include <cmath>

#include "core/json.h"

namespace alt {

using json::Value;

State State::defaults() {
  State s;
  const auto& g = ref::kGlobal;
  s.env = g.env;
  s.vol = g.vol;
  s.age = g.age;
  s.aging = g.aging;
  s.drift = g.drift;
  s.session = g.session;
  s.desc = g.desc;
  for (int env = 0; env < ref::kEnvCount; ++env) {
    const auto& d = ref::kEnvs[env];
    EnvState& es = s.e[env];
    for (int i = 0; i < d.defaultCount; ++i) {
      es.p[d.defaults[i].key] = d.defaults[i].value;
      es.has[d.defaults[i].key] = true;
    }
    es.cycle = d.cycleDefault;
    const std::u16string seed = json::utf8ToUtf16(d.seedDefault);
    s.setSeed(env, seed.data(), static_cast<int>(seed.size()));
  }
  return s;
}

void State::setSeed(int env, const char16_t* s, int n) {
  n = std::min(n, 64);
  std::copy(s, s + n, e[env].seed);
  e[env].seedLen = n;
}

double State::get(int env, int key) const { return key == ref::kCardKeyAge ? age : e[env].p[key]; }

void State::set(int env, int key, double v) {
  if (key == ref::kCardKeyAge) age = v;
  else e[env].p[key] = v;
}

namespace {
int envIndex(const std::string& k) {
  for (int i = 0; i < ref::kEnvCount; ++i) if (k == ref::kEnvKeys[i]) return i;
  return -1;
}
}  // namespace

void State::merge(const std::string& text) {
  if (text.empty()) return;
  Value j;
  try { j = json::parse(text); } catch (...) { return; }  // the reference ignores bad JSON (try/catch)
  if (!j.isObject()) return;
  if (const Value* v = j.find("env"); v && v->isString() && envIndex(v->str) >= 0) env = envIndex(v->str);
  if (const Value* v = j.find("vol"); v && v->isNumber()) vol = v->num;
  if (const Value* v = j.find("age"); v && v->isNumber()) age = v->num;
  if (const Value* v = j.find("aging"); v && v->isBool()) aging = v->b;
  if (const Value* v = j.find("drift"); v && v->isBool()) drift = v->b;
  if (const Value* v = j.find("session"); v && v->isNumber()) session = static_cast<int>(v->num);
  if (const Value* v = j.find("desc"); v && v->isNumber()) desc = static_cast<int>(v->num);
  const Value* es = j.find("e");
  if (!es || !es->isObject()) return;
  for (int env = 0; env < ref::kEnvCount; ++env) {
    const Value* src = es->find(ref::kEnvKeys[env]);
    if (!src || !src->isObject()) continue;
    EnvState& d = e[env];
    for (int k = 0; k < ref::kKeyCount; ++k) {
      if (!d.has[k]) continue;
      if (const Value* v = src->find(ref::kKeyNames[k]); v && v->isNumber()) d.p[k] = v->num;
    }
    if (ref::kEnvs[env].hasCycle)
      if (const Value* v = src->find("cycle"); v && v->isBool()) d.cycle = v->b;
    if (const Value* v = src->find("seed"); v && v->isString()) {
      const std::u16string s = json::utf8ToUtf16(v->str);
      setSeed(env, s.data(), static_cast<int>(s.size()));
    }
  }
}

std::string State::toJson() const {
  auto number = [](double x) { Value v; v.type = Value::Type::Number; v.num = x; return v; };
  auto boolean = [](bool x) { Value v; v.type = Value::Type::Bool; v.b = x; return v; };
  auto string = [](const std::string& x) { Value v; v.type = Value::Type::String; v.str = x; return v; };
  Value root;
  root.type = Value::Type::Object;
  root.obj.emplace_back("env", string(ref::kEnvKeys[env]));
  root.obj.emplace_back("vol", number(vol));
  root.obj.emplace_back("age", number(age));
  root.obj.emplace_back("aging", boolean(aging));
  root.obj.emplace_back("drift", boolean(drift));
  root.obj.emplace_back("session", number(session));
  root.obj.emplace_back("desc", number(desc));
  Value es;
  es.type = Value::Type::Object;
  for (int env = 0; env < ref::kEnvCount; ++env) {
    Value o;
    o.type = Value::Type::Object;
    const auto& d = ref::kEnvs[env];
    for (int i = 0; i < d.defaultCount; ++i) {
      const int k = d.defaults[i].key;
      o.obj.emplace_back(ref::kKeyNames[k], number(e[env].p[k]));
    }
    if (d.hasCycle) o.obj.emplace_back("cycle", boolean(e[env].cycle));
    o.obj.emplace_back("seed", string(json::utf16ToUtf8(seed(env))));
    es.obj.emplace_back(ref::kEnvKeys[env], std::move(o));
  }
  root.obj.emplace_back("e", std::move(es));
  return json::stringify(root);
}

}  // namespace alt
