// Device output abstraction. Android uses Oboe (ARCHITECTURE §4.4); host builds have no device.
#pragma once

#include <memory>

namespace alt {

class Engine;

class AudioOutput {
 public:
  virtual ~AudioOutput() = default;
  // Opens the stream; returns the device sample rate, or <= 0 on failure.
  virtual double open(double preferredSampleRate) = 0;
  virtual void attach(Engine* engine) = 0;
  virtual bool start() = 0;
  virtual void stop() = 0;
  virtual void close() = 0;
  // Output latency from presentation timestamps, in ms (-1 if unknown). Not for the audio thread.
  virtual double latencyMs() = 0;
};

// Returns the platform output, or nullptr when there is no device output (host builds).
std::unique_ptr<AudioOutput> makePlatformOutput();

}  // namespace alt
