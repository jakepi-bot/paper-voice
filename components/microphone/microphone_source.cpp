#include "microphone_source.h"

#include <array>

#include "esphome/core/hal.h"
#include "esphome/core/log.h"

#include <gain.h>         // esp-audio-libs
#include <pcm_convert.h>  // esp-audio-libs

namespace esphome::microphone {

// Builds the exact LinearGain for an integer factor without the float dB conversion: the factor is
// mantissa / 2^31 * 2^exponent, with the exponent set to the factor's bit width.
static esp_audio_libs::gain::LinearGain factor_to_linear_gain(uint32_t factor) {
  esp_audio_libs::gain::LinearGain gain;
  gain.exponent = 32 - __builtin_clz(factor);
  gain.mantissa_q31 = static_cast<int32_t>(factor << (31 - gain.exponent));
  return gain;
}

audio::AudioStreamInfo MicrophoneSource::get_audio_stream_info() {
  return audio::AudioStreamInfo(this->bits_per_sample_, this->channels_.count(),
                                this->mic_->get_audio_stream_info().get_sample_rate());
}

void MicrophoneSource::start() {
  if (!this->enabled_ && !this->passive_) {
    this->enabled_ = true;
    this->mic_->start();
  }
}

void MicrophoneSource::stop() {
  if (this->enabled_ && !this->passive_) {
    this->enabled_ = false;
    this->mic_->stop();
    this->processed_samples_.reset();
  }
}

void MicrophoneSource::process_audio_(std::span<const uint8_t> data, const audio::AudioStreamInfo &source_info,
                                      std::vector<uint8_t> &filtered_data) {
  const uint32_t total_frames = source_info.bytes_to_frames(data.size());
  const uint8_t target_bytes_per_sample = (this->bits_per_sample_ + 7) / 8;

  // Enabled channels in ascending order, which is their order in each output frame
  std::array<uint8_t, 8> channel_map;
  uint8_t target_channels = 0;
  for (size_t channel = 0; channel < this->channels_.size(); ++channel) {
    if (this->channels_.test(channel)) {
      channel_map[target_channels++] = static_cast<uint8_t>(channel);
    }
  }

  filtered_data.resize(static_cast<size_t>(total_frames) * target_bytes_per_sample * target_channels);

  // Applies the gain at full precision before narrowing; samples saturate at full scale, and narrowing rounds
  esp_audio_libs::pcm_convert::copy_frames_with_gain(data.data(), filtered_data.data(), source_info.samples_to_bytes(1),
                                                     source_info.get_channels(), target_bytes_per_sample,
                                                     channel_map.data(), target_channels,
                                                     factor_to_linear_gain(this->gain_factor_), total_frames);
  // --- pvdiag: input level + clipping stats (5 s summary, 16-bit mono only) ---
  if (target_bytes_per_sample == 2 && target_channels == 1 && source_info.get_bits_per_sample() == 16) {
    static uint32_t diag_last_ms = 0;
    static uint16_t diag_raw_peak = 0;
    static uint16_t diag_post_peak = 0;
    static uint32_t diag_sat = 0;
    static uint32_t diag_frames = 0;
    const int16_t *raw = reinterpret_cast<const int16_t *>(data.data());
    const int16_t *post = reinterpret_cast<const int16_t *>(filtered_data.data());
    for (uint32_t i = 0; i < total_frames; i++) {
      int32_t a = raw[i];
      if (a < 0)
        a = -a;
      if (a > diag_raw_peak)
        diag_raw_peak = (uint16_t) a;
      int32_t b = post[i];
      if (b < 0)
        b = -b;
      if (b > diag_post_peak)
        diag_post_peak = (uint16_t) b;
      if (b >= 32767)
        diag_sat++;
    }
    diag_frames += total_frames;
    const uint32_t now = millis();
    if (diag_last_ms == 0)
      diag_last_ms = now;
    if (now - diag_last_ms >= 5000) {
      ESP_LOGI("micdiag", "raw_peak=%u post_peak=%u sat=%.2f%% gain=%d n=%u", (unsigned) diag_raw_peak,
               (unsigned) diag_post_peak, diag_frames ? (100.0f * diag_sat / diag_frames) : 0.0f,
               (int) this->gain_factor_, (unsigned) diag_frames);
      diag_last_ms = now;
      diag_raw_peak = 0;
      diag_post_peak = 0;
      diag_sat = 0;
      diag_frames = 0;
    }
  }
}

}  // namespace esphome::microphone
