// The lo-fi instrument bank (L656-L712): physical models rendered once, then played like a
// sampler. Exact ports of rRhodes, rPluck, rBass, rGuitar, rKick, rSnare, rRim, rBrush, rHat with
// the reference's sample rates (32 kHz, bass 16 kHz) and note grid (ARCHITECTURE §4.3).
#pragma once

#include <memory>
#include <vector>

#include "core/rng.h"
#include "wa/nodes.h"

namespace alt {

struct LofiBank {
  struct Entry { int m; std::shared_ptr<wa::AudioBuffer> b; };
  std::shared_ptr<wa::AudioBuffer> kick, snare, rim, brush, hats[3];
  std::vector<Entry> bs, rhS, rhH, gt;

  // buildBank() (L705-L711), in the reference's order of noise use.
  static std::unique_ptr<LofiBank> build(Rng& noise);
};

namespace bank {
// The renderers, exposed for the golden tests. Each returns the Float32Array of the reference.
std::vector<float> rRhodes(double f, double vel, double sr, Rng& R);
std::vector<float> rPluck(double f, double sr, double dur, double tau, double S, double excLp, double noise, double pos, Rng& R);
std::vector<float> rBass(double f, double sr, Rng& R);
std::vector<float> rGuitar(double f, double sr, Rng& R);
std::vector<float> rKick(double sr, Rng& R);
std::vector<float> rSnare(double sr, Rng& R);
std::vector<float> rRim(double sr, Rng& R);
std::vector<float> rBrush(double sr, Rng& R);
std::vector<float> rHat(double sr, Rng& R);
}  // namespace bank

}  // namespace alt
