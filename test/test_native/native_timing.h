#pragma once

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <vector>

namespace NativeTiming {
constexpr std::uint64_t kSchedulerNoiseThresholdNs = 1500;
constexpr std::uint32_t kCalibrationSamples = 2048;

struct Results {
  std::uint64_t averageCallbackNs = 0;
  std::uint64_t worstCallbackNs = 0;
  std::uint64_t percentile99_9CallbackNs = 0;
  std::uint64_t rawWorstNs = 0;
  std::uint32_t schedulerOutliers = 0;
  std::uint32_t sampleCount = 0;
};

inline std::uint64_t nowNs() {
  using Clock = std::chrono::steady_clock;
  return static_cast<std::uint64_t>(
      std::chrono::duration_cast<std::chrono::nanoseconds>(
          Clock::now().time_since_epoch())
          .count());
}

inline std::uint64_t clockOverheadNs() {
  std::array<std::uint64_t, kCalibrationSamples> samples{};
  for (std::uint64_t& sample : samples) {
    const std::uint64_t start = nowNs();
    sample = nowNs() - start;
  }
  std::sort(samples.begin(), samples.end());
  return samples[samples.size() / 2];
}

template <typename Callback>
inline Results measure(Callback callback, std::uint32_t iterations) {
  const std::uint64_t overheadNs = clockOverheadNs();
  std::uint64_t totalCallbackNs = 0;
  std::vector<std::uint64_t> callbackSamples;
  callbackSamples.reserve(iterations);
  Results results;

  for (std::uint32_t i = 0; i < iterations; ++i) {
    const std::uint64_t start = nowNs();
    callback();
    const std::uint64_t elapsedNs = nowNs() - start;
    if (elapsedNs > results.rawWorstNs)
      results.rawWorstNs = elapsedNs;

    const std::uint64_t callbackNs =
        elapsedNs > overheadNs ? elapsedNs - overheadNs : 0;
    if (elapsedNs > overheadNs + kSchedulerNoiseThresholdNs) {
      ++results.schedulerOutliers;
    } else {
      totalCallbackNs += callbackNs;
      callbackSamples.push_back(callbackNs);
      if (callbackNs > results.worstCallbackNs)
        results.worstCallbackNs = callbackNs;
    }
    ++results.sampleCount;
  }

  if (!callbackSamples.empty()) {
    results.averageCallbackNs = totalCallbackNs / callbackSamples.size();
    const std::size_t percentileIndex =
        (callbackSamples.size() * 999) / 1000;
    std::nth_element(callbackSamples.begin(),
                     callbackSamples.begin() + percentileIndex,
                     callbackSamples.end());
    results.percentile99_9CallbackNs = callbackSamples[percentileIndex];
  }
  return results;
}
}
