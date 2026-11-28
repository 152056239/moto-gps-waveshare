#include "voice_prompt_player.h"

#include <algorithm>
#include <cstddef>
#include <cstdint>

#include "bsp/esp-bsp.h"
#include "esp_log.h"

namespace {
constexpr char kTag[] = "voice_prompt";
constexpr std::uint32_t kSampleRate = 22'050;
constexpr std::uint32_t kInterPromptSilenceMs = 70;

#define DECLARE_PROMPT_ASSET(name)                                      \
  extern const std::uint8_t name##_start[]                              \
      asm("_binary_" #name "_pcm_start");                             \
  extern const std::uint8_t name##_end[]                                \
      asm("_binary_" #name "_pcm_end")

DECLARE_PROMPT_ASSET(voice_ready);
DECLARE_PROMPT_ASSET(navigation_started);
DECLARE_PROMPT_ASSET(ahead_300);
DECLARE_PROMPT_ASSET(ahead_100);
DECLARE_PROMPT_ASSET(ahead_50);
DECLARE_PROMPT_ASSET(now);
DECLARE_PROMPT_ASSET(straight);
DECLARE_PROMPT_ASSET(slight_left);
DECLARE_PROMPT_ASSET(left);
DECLARE_PROMPT_ASSET(slight_right);
DECLARE_PROMPT_ASSET(right);
DECLARE_PROMPT_ASSET(uturn);
DECLARE_PROMPT_ASSET(roundabout);
DECLARE_PROMPT_ASSET(exit);
DECLARE_PROMPT_ASSET(rerouting);
DECLARE_PROMPT_ASSET(arrived);

#undef DECLARE_PROMPT_ASSET

struct PromptAsset {
  const std::uint8_t* start;
  const std::uint8_t* end;
  const char* name;
};

PromptAsset asset_for(VoicePrompt prompt) {
#define PROMPT_ASSET(value, symbol) \
  case VoicePrompt::value: return {symbol##_start, symbol##_end, #symbol}
  switch (prompt) {
    PROMPT_ASSET(VoiceReady, voice_ready);
    PROMPT_ASSET(NavigationStarted, navigation_started);
    PROMPT_ASSET(Ahead300, ahead_300);
    PROMPT_ASSET(Ahead100, ahead_100);
    PROMPT_ASSET(Ahead50, ahead_50);
    PROMPT_ASSET(Now, now);
    PROMPT_ASSET(Straight, straight);
    PROMPT_ASSET(SlightLeft, slight_left);
    PROMPT_ASSET(Left, left);
    PROMPT_ASSET(SlightRight, slight_right);
    PROMPT_ASSET(Right, right);
    PROMPT_ASSET(UTurn, uturn);
    PROMPT_ASSET(Roundabout, roundabout);
    PROMPT_ASSET(Exit, exit);
    PROMPT_ASSET(Rerouting, rerouting);
    PROMPT_ASSET(Arrived, arrived);
  }
#undef PROMPT_ASSET
  return {};
}
}  // namespace

bool VoicePromptPlayer::start(int volume_percent) {
  if (task_ != nullptr) return true;
  codec_ = bsp_audio_codec_speaker_init();
  if (codec_ == nullptr) {
    ESP_LOGE(kTag, "ES8311 speaker initialization failed");
    return false;
  }

  esp_codec_dev_sample_info_t format{};
  format.bits_per_sample = 16;
  format.channel = 1;
  format.sample_rate = kSampleRate;
  if (esp_codec_dev_open(codec_, &format) != ESP_CODEC_DEV_OK) {
    ESP_LOGE(kTag, "ES8311 output open failed");
    return false;
  }
  if (esp_codec_dev_set_out_vol(codec_, volume_percent) != ESP_CODEC_DEV_OK) {
    ESP_LOGE(kTag, "ES8311 volume configuration failed");
    return false;
  }

  queue_ = xQueueCreate(6, sizeof(VoiceSequence));
  if (queue_ == nullptr) {
    ESP_LOGE(kTag, "voice queue allocation failed");
    return false;
  }
  if (xTaskCreate(playback_task, "moto_voice", 4'096, this, 3,
                  &task_) != pdPASS) {
    ESP_LOGE(kTag, "voice playback task allocation failed");
    task_ = nullptr;
    return false;
  }
  ESP_LOGI(kTag, "ES8311 voice ready: 22050 Hz mono 16-bit, volume=%d%%",
           volume_percent);
  return enqueue(VoicePrompt::VoiceReady);
}

bool VoicePromptPlayer::enqueue(const VoiceSequence& sequence) noexcept {
  if (queue_ == nullptr || sequence.empty()) return false;
  if (xQueueSend(queue_, &sequence, 0) == pdTRUE) return true;
  ESP_LOGW(kTag, "voice queue full; replacing queued announcements");
  xQueueReset(queue_);
  return xQueueSend(queue_, &sequence, 0) == pdTRUE;
}

bool VoicePromptPlayer::enqueue(VoicePrompt prompt) noexcept {
  VoiceSequence sequence{};
  sequence.prompts[0] = prompt;
  sequence.count = 1;
  return enqueue(sequence);
}

void VoicePromptPlayer::playback_task(void* context) {
  static_cast<VoicePromptPlayer*>(context)->run();
}

void VoicePromptPlayer::run() {
  VoiceSequence sequence{};
  while (true) {
    if (xQueueReceive(queue_, &sequence, portMAX_DELAY) != pdTRUE) continue;
    const std::uint8_t count = std::min<std::uint8_t>(sequence.count, 2);
    for (std::uint8_t index = 0; index < count; ++index) {
      play(sequence.prompts[index]);
      if (index + 1U < count) {
        vTaskDelay(pdMS_TO_TICKS(kInterPromptSilenceMs));
      }
    }
  }
}

bool VoicePromptPlayer::play(VoicePrompt prompt) {
  const PromptAsset asset = asset_for(prompt);
  if (asset.start == nullptr || asset.end <= asset.start) return false;
  const std::size_t size = static_cast<std::size_t>(asset.end - asset.start);
  ESP_LOGI(kTag, "playing %s (%u bytes)", asset.name,
           static_cast<unsigned>(size));
  const int result = esp_codec_dev_write(
      codec_, const_cast<std::uint8_t*>(asset.start),
      static_cast<int>(size));
  if (result != ESP_CODEC_DEV_OK) {
    ESP_LOGE(kTag, "playback failed for %s: 0x%x", asset.name, result);
    return false;
  }
  return true;
}
