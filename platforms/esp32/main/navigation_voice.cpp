#include "navigation_voice.h"

#include <algorithm>

namespace {
constexpr std::uint64_t kAnnouncementCooldownMs = 2'500;

VoiceSequence one_prompt(VoicePrompt prompt) {
  VoiceSequence sequence{};
  sequence.prompts[0] = prompt;
  sequence.count = 1;
  return sequence;
}

VoiceSequence maneuver_prompt(VoicePrompt distance, VoicePrompt action) {
  VoiceSequence sequence{};
  sequence.prompts[0] = distance;
  sequence.prompts[1] = action;
  sequence.count = 2;
  return sequence;
}
}  // namespace

VoicePrompt NavigationVoiceScheduler::action_prompt(
    moto::nav::ManeuverType maneuver) noexcept {
  using Maneuver = moto::nav::ManeuverType;
  switch (maneuver) {
    case Maneuver::SlightLeft: return VoicePrompt::SlightLeft;
    case Maneuver::Left:
    case Maneuver::SharpLeft: return VoicePrompt::Left;
    case Maneuver::SlightRight: return VoicePrompt::SlightRight;
    case Maneuver::Right:
    case Maneuver::SharpRight: return VoicePrompt::Right;
    case Maneuver::UTurnLeft:
    case Maneuver::UTurnRight: return VoicePrompt::UTurn;
    case Maneuver::Roundabout: return VoicePrompt::Roundabout;
    case Maneuver::Exit: return VoicePrompt::Exit;
    case Maneuver::Arrive: return VoicePrompt::Arrived;
    case Maneuver::Unknown:
    case Maneuver::Continue: return VoicePrompt::Straight;
  }
  return VoicePrompt::Straight;
}

VoiceSequence NavigationVoiceScheduler::evaluate(
    const NavigationVoiceEvent& event) noexcept {
  const bool route_changed = event.route_token != route_token_ ||
                             event.route_generation != route_generation_;
  if (route_changed) {
    route_token_ = event.route_token;
    route_generation_ = event.route_generation;
    maneuver_id_ = 0;
    maneuver_ = moto::nav::ManeuverType::Unknown;
    announced_distance_band_ = 0;
    navigation_started_announced_ = false;
  }

  const bool maneuver_changed = event.maneuver_id != maneuver_id_ ||
                                event.maneuver != maneuver_;
  if (maneuver_changed) {
    maneuver_id_ = event.maneuver_id;
    maneuver_ = event.maneuver;
    announced_distance_band_ = 0;
  }

  if (event.state == moto::nav::NavState::Arrived &&
      previous_state_ != moto::nav::NavState::Arrived) {
    previous_state_ = event.state;
    previous_off_route_ = event.off_route;
    last_announcement_ms_ = event.timestamp_ms;
    return one_prompt(VoicePrompt::Arrived);
  }

  const bool rerouting_started =
      (event.state == moto::nav::NavState::Rerouting &&
       previous_state_ != moto::nav::NavState::Rerouting) ||
      (event.off_route && !previous_off_route_);
  if (rerouting_started) {
    previous_state_ = event.state;
    previous_off_route_ = event.off_route;
    last_announcement_ms_ = event.timestamp_ms;
    return one_prompt(VoicePrompt::Rerouting);
  }

  const bool navigating = event.state == moto::nav::NavState::Navigating;
  const bool just_started = navigating &&
                            (route_changed ||
                             previous_state_ != moto::nav::NavState::Navigating);
  previous_state_ = event.state;
  previous_off_route_ = event.off_route;

  if (!navigating || !event.has_next_maneuver) {
    return {};
  }

  std::uint8_t distance_band = 0;
  VoicePrompt distance_prompt = VoicePrompt::Ahead300;
  if (event.distance_to_maneuver_m <= 20) {
    distance_band = 4;
    distance_prompt = VoicePrompt::Now;
  } else if (event.distance_to_maneuver_m <= 60) {
    distance_band = 3;
    distance_prompt = VoicePrompt::Ahead50;
  } else if (event.distance_to_maneuver_m <= 120) {
    distance_band = 2;
    distance_prompt = VoicePrompt::Ahead100;
  } else if (event.distance_to_maneuver_m <= 350) {
    distance_band = 1;
    distance_prompt = VoicePrompt::Ahead300;
  }

  const bool cooldown_complete = last_announcement_ms_ == 0 ||
      event.timestamp_ms >= last_announcement_ms_ + kAnnouncementCooldownMs;
  if (distance_band > announced_distance_band_ && cooldown_complete) {
    announced_distance_band_ = distance_band;
    navigation_started_announced_ = true;
    last_announcement_ms_ = event.timestamp_ms;
    const VoicePrompt action = action_prompt(event.maneuver);
    if (action == VoicePrompt::Arrived) {
      return one_prompt(VoicePrompt::Arrived);
    }
    return maneuver_prompt(distance_prompt, action);
  }

  if (just_started && !navigation_started_announced_ &&
      distance_band == 0 && cooldown_complete) {
    navigation_started_announced_ = true;
    last_announcement_ms_ = event.timestamp_ms;
    return one_prompt(VoicePrompt::NavigationStarted);
  }
  return {};
}

void NavigationVoiceScheduler::reset() noexcept {
  *this = {};
}
