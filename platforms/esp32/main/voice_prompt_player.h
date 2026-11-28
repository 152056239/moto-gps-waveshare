#pragma once

#include "navigation_voice.h"

#include "esp_codec_dev.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

class VoicePromptPlayer {
 public:
  bool start(int volume_percent = 80);
  bool enqueue(const VoiceSequence& sequence) noexcept;
  bool enqueue(VoicePrompt prompt) noexcept;

 private:
  static void playback_task(void* context);
  void run();
  bool play(VoicePrompt prompt);

  esp_codec_dev_handle_t codec_ = nullptr;
  QueueHandle_t queue_ = nullptr;
  TaskHandle_t task_ = nullptr;
};
