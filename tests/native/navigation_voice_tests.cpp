#include <cstdlib>
#include <iostream>

#include "navigation_voice.h"

namespace {
void require(bool condition, const char* message) {
  if (condition) return;
  std::cerr << "FAIL: " << message << '\n';
  std::exit(1);
}

void require_sequence(const VoiceSequence& actual, VoicePrompt first,
                      const char* message) {
  require(actual.count == 1, message);
  require(actual.prompts[0] == first, message);
}

void require_sequence(const VoiceSequence& actual, VoicePrompt first,
                      VoicePrompt second, const char* message) {
  require(actual.count == 2, message);
  require(actual.prompts[0] == first, message);
  require(actual.prompts[1] == second, message);
}
}  // namespace

int main() {
  NavigationVoiceScheduler scheduler;
  NavigationVoiceEvent event{};
  event.state = moto::nav::NavState::Navigating;
  event.route_token = 11;
  event.route_generation = 1;
  event.maneuver_id = 7;
  event.maneuver = moto::nav::ManeuverType::Right;
  event.has_next_maneuver = true;
  event.distance_to_maneuver_m = 500;
  event.timestamp_ms = 1'000;

  require_sequence(scheduler.evaluate(event), VoicePrompt::NavigationStarted,
                   "route start must be announced once");
  event.timestamp_ms = 2'000;
  require(scheduler.evaluate(event).empty(),
          "unchanged route start must stay silent");

  event.distance_to_maneuver_m = 320;
  event.timestamp_ms = 4'000;
  require_sequence(scheduler.evaluate(event), VoicePrompt::Ahead300,
                   VoicePrompt::Right, "300 metre right prompt");
  event.distance_to_maneuver_m = 300;
  event.timestamp_ms = 7'000;
  require(scheduler.evaluate(event).empty(),
          "one maneuver distance band must not repeat");

  event.distance_to_maneuver_m = 110;
  event.timestamp_ms = 10'000;
  require_sequence(scheduler.evaluate(event), VoicePrompt::Ahead100,
                   VoicePrompt::Right, "100 metre right prompt");
  event.distance_to_maneuver_m = 55;
  event.timestamp_ms = 13'000;
  require_sequence(scheduler.evaluate(event), VoicePrompt::Ahead50,
                   VoicePrompt::Right, "50 metre right prompt");
  event.distance_to_maneuver_m = 15;
  event.timestamp_ms = 16'000;
  require_sequence(scheduler.evaluate(event), VoicePrompt::Now,
                   VoicePrompt::Right, "immediate right prompt");

  event.maneuver_id = 8;
  event.maneuver = moto::nav::ManeuverType::Left;
  event.distance_to_maneuver_m = 90;
  event.timestamp_ms = 19'000;
  require_sequence(scheduler.evaluate(event), VoicePrompt::Ahead100,
                   VoicePrompt::Left, "new maneuver resets distance bands");

  event.state = moto::nav::NavState::Rerouting;
  event.off_route = true;
  event.timestamp_ms = 22'000;
  require_sequence(scheduler.evaluate(event), VoicePrompt::Rerouting,
                   "off-route transition must be announced");
  event.timestamp_ms = 25'000;
  require(scheduler.evaluate(event).empty(),
          "rerouting state must not repeat");

  event.state = moto::nav::NavState::Arrived;
  event.off_route = false;
  event.timestamp_ms = 28'000;
  require_sequence(scheduler.evaluate(event), VoicePrompt::Arrived,
                   "arrival transition must be announced");
  event.timestamp_ms = 31'000;
  require(scheduler.evaluate(event).empty(),
          "arrival state must not repeat");

  event.state = moto::nav::NavState::Navigating;
  event.route_token = 12;
  event.route_generation = 1;
  event.maneuver_id = 9;
  event.maneuver = moto::nav::ManeuverType::SlightLeft;
  event.distance_to_maneuver_m = 700;
  event.timestamp_ms = 34'000;
  require_sequence(scheduler.evaluate(event), VoicePrompt::NavigationStarted,
                   "new route while navigating must announce route start");

  std::cout << "navigation voice tests passed\n";
  return 0;
}
