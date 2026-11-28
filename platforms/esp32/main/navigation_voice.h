#pragma once

#include <array>
#include <cstdint>

#include "port_api/nav_types.hpp"

enum class VoicePrompt : std::uint8_t {
  VoiceReady = 0,
  NavigationStarted,
  Ahead300,
  Ahead100,
  Ahead50,
  Now,
  Straight,
  SlightLeft,
  Left,
  SlightRight,
  Right,
  UTurn,
  Roundabout,
  Exit,
  Rerouting,
  Arrived,
};

struct VoiceSequence {
  std::array<VoicePrompt, 2> prompts{};
  std::uint8_t count = 0;

  [[nodiscard]] bool empty() const noexcept { return count == 0; }
};

struct NavigationVoiceEvent {
  moto::nav::NavState state = moto::nav::NavState::Idle;
  moto::nav::ManeuverType maneuver = moto::nav::ManeuverType::Unknown;
  std::uint32_t route_token = 0;
  std::uint32_t route_generation = 0;
  std::uint32_t maneuver_id = 0;
  std::uint32_t distance_to_maneuver_m = 0;
  std::uint64_t timestamp_ms = 0;
  bool has_next_maneuver = false;
  bool off_route = false;
};

class NavigationVoiceScheduler {
 public:
  [[nodiscard]] VoiceSequence evaluate(
      const NavigationVoiceEvent& event) noexcept;
  void reset() noexcept;

 private:
  [[nodiscard]] static VoicePrompt action_prompt(
      moto::nav::ManeuverType maneuver) noexcept;

  moto::nav::NavState previous_state_ = moto::nav::NavState::Idle;
  std::uint32_t route_token_ = 0;
  std::uint32_t route_generation_ = 0;
  std::uint32_t maneuver_id_ = 0;
  moto::nav::ManeuverType maneuver_ = moto::nav::ManeuverType::Unknown;
  std::uint64_t last_announcement_ms_ = 0;
  std::uint8_t announced_distance_band_ = 0;
  bool previous_off_route_ = false;
  bool navigation_started_announced_ = false;
};
