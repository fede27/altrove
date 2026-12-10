// Offline render of a scenario (seed + state from a golden trace) with the native engine, and
// comparison with the reference rendered by Chrome (tools/reference/render-chrome-world.mjs).
// Usage: altrove_render <trace.json> <seconds> <out-dir> [chrome.f32]
// Writes <out-dir>/<scenario>.native.f32 and .wav (and chrome .wav when given); prints levels.
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "core/json.h"
#include "engine/engine.h"
#include "world/lofi_bank.h"

using namespace alt;
#ifdef ALTROVE_PROFILE
namespace alt::wa { extern double gProfile[16]; extern long long gProfileCount[16]; }
#endif

static std::string readFile(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

static void writeWav(const std::string& path, const std::vector<float>& L, const std::vector<float>& R, int sr) {
  std::ofstream f(path, std::ios::binary);
  const uint32_t n = static_cast<uint32_t>(L.size()), bytes = n * 4;
  auto u32 = [&](uint32_t v) { f.write(reinterpret_cast<const char*>(&v), 4); };
  auto u16 = [&](uint16_t v) { f.write(reinterpret_cast<const char*>(&v), 2); };
  f.write("RIFF", 4); u32(36 + bytes); f.write("WAVEfmt ", 8); u32(16); u16(1); u16(2); u32(sr); u32(sr * 4); u16(4); u16(16);
  f.write("data", 4); u32(bytes);
  for (uint32_t i = 0; i < n; ++i)
    for (float x : {L[i], R[i]}) { const int16_t s = static_cast<int16_t>(std::lround(std::max(-1.0f, std::min(1.0f, x)) * 32767)); f.write(reinterpret_cast<const char*>(&s), 2); }
}

static double db(double x) { return 20 * std::log10(std::max(x, 1e-12)); }

int main(int argc, char** argv) {
  if (argc < 4) { std::fprintf(stderr, "usage: altrove_render <trace.json> <seconds> <out-dir> [chrome.f32]\n"); return 2; }
  const auto sc = json::parse(readFile(argv[1]));
  const double seconds = std::atof(argv[2]);
  const std::string outDir = argv[3], name = sc["scenario"].str;
  const int sr = 48000;
  EngineOptions o;
  o.diceSeed = static_cast<uint32_t>(sc["diceSeed"].num);
  o.worker = false;
  Engine e(sr, o);
  uint32_t hashes[ref::kEnvCount];
  for (int i = 0; i < ref::kEnvCount; ++i) hashes[i] = static_cast<uint32_t>(sc["seedHashes"][i].num);
  e.loadState(sc["state"].str, hashes);
  std::unique_ptr<LofiBank> bank;
  if (sc["bank"].b) {  // built from the noise stream as the reference does after initAudio (render-chrome-world)
    Rng n = e.world().noiseStream();
    bank = LofiBank::build(n);
    e.world().setBank(bank.get());
  }
  if (sc["guest"].size()) {
    AltCommand gc{};
    gc.type = ALT_CMD_SET_GUEST;
    gc.a = static_cast<int32_t>(static_cast<int64_t>(sc["guest"]["lo"].num));
    gc.b = static_cast<int32_t>(static_cast<int64_t>(sc["guest"]["hi"].num));
    const auto& tx = sc["guest"]["text"];
    gc.text_len = static_cast<int32_t>(std::min<size_t>(tx.size(), 64));
    for (int i = 0; i < gc.text_len; ++i) gc.text[i] = static_cast<uint16_t>(tx[i].num);
    e.post(gc);
  }
  AltCommand play{};
  play.type = ALT_CMD_PLAY;
  play.a = 1;
  e.post(play);
  const size_t frames = static_cast<size_t>(std::lround(seconds * sr));
  std::vector<float> L(frames), R(frames), buf(2 * 4096);
  for (size_t done = 0; done < frames;) {
    const int n = static_cast<int>(std::min<size_t>(4096, frames - done));
    e.render(buf.data(), n);
    for (int i = 0; i < n; ++i) { L[done + i] = buf[2 * i]; R[done + i] = buf[2 * i + 1]; }
    done += n;
  }
  {
    std::ofstream f(outDir + "/" + name + ".native.f32", std::ios::binary);
    f.write(reinterpret_cast<const char*>(L.data()), frames * 4);
    f.write(reinterpret_cast<const char*>(R.data()), frames * 4);
  }
  writeWav(outDir + "/" + name + ".native.wav", L, R, sr);
  AltDiagnostics d{};
  e.diagnostics(d);
  double peak = 0, sum = 0;
  for (size_t i = 0; i < frames; ++i) { peak = std::max({peak, std::fabs(static_cast<double>(L[i])), std::fabs(static_cast<double>(R[i]))}); sum += L[i] * L[i] + R[i] * R[i]; }
  std::printf("native: %.0f s, peak %.2f dBFS, rms %.2f dBFS, clamped %lld, non-finite %lld, stolen voices %lld\n", seconds, db(peak),
              db(std::sqrt(sum / (2.0 * frames))), d.clamped_samples, d.nonfinite_samples, d.stolen_voices);

#ifdef ALTROVE_PROFILE
  {
    const char* names[] = {"gain", "biquad", "oscillator", "panner", "bufferSource", "waveShaper", "delay", "convolver", "compressor", "destination"};
    double total = 0;
    for (int k = 0; k < 10; ++k) total += wa::gProfile[k];
    for (int k = 0; k < 10; ++k)
      if (wa::gProfileCount[k])
        std::printf("  %-13s %6.2f s (%4.1f%%)  %8.0f ns/call  calls %lld\n", names[k], wa::gProfile[k], 100 * wa::gProfile[k] / total,
                    1e9 * wa::gProfile[k] / wa::gProfileCount[k], wa::gProfileCount[k]);
  }
#endif
  if (argc < 5) return 0;
  const std::string raw = readFile(argv[4]);
  if (raw.size() != frames * 8) { std::fprintf(stderr, "chrome render has %zu frames, expected %zu\n", raw.size() / 8, frames); return 1; }
  std::vector<float> c(frames * 2);
  std::memcpy(c.data(), raw.data(), raw.size());
  std::vector<float> CL(c.begin(), c.begin() + frames), CR(c.begin() + frames, c.end());
  writeWav(outDir + "/" + name + ".chrome.wav", CL, CR, sr);
  double cpeak = 0, csum = 0, esum = 0, maxd = 0;
  for (size_t i = 0; i < frames; ++i) {
    for (int ch = 0; ch < 2; ++ch) {
      const double a = ch ? R[i] : L[i], b = ch ? CR[i] : CL[i];
      cpeak = std::max(cpeak, std::fabs(b));
      csum += b * b;
      esum += (a - b) * (a - b);
      maxd = std::max(maxd, std::fabs(a - b));
    }
  }
  std::printf("chrome: peak %.2f dBFS, rms %.2f dBFS\n", db(cpeak), db(std::sqrt(csum / (2.0 * frames))));
  std::printf("difference: max |diff| %.2e, SNR %.1f dB\n", maxd, db(std::sqrt(csum / (esum + 1e-30))));
  std::printf("per second (native rms / chrome rms dB):");
  for (size_t s0 = 0; s0 + sr <= frames; s0 += sr * 5) {
    double a = 0, b = 0;
    for (size_t i = s0; i < s0 + sr; ++i) { a += L[i] * L[i] + R[i] * R[i]; b += CL[i] * CL[i] + CR[i] * CR[i]; }
    std::printf(" %zus:%.1f/%.1f", s0 / sr, db(std::sqrt(a / (2.0 * sr))), db(std::sqrt(b / (2.0 * sr))));
  }
  std::printf("\n");
  return 0;
}
