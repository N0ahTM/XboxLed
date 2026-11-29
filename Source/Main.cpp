// xboxled: turns the glowing Xbox button of every Xbox controller off (or dims it) as soon as the controller connects.
// Runs invisibly in the background.
//
//   xboxled                 LED off
//   xboxled <brightness>    LED on with brightness 1..50 (0 = off)
#include <windows.h>

#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cstdint>
#include <memory>
#include <optional>
#include <string_view>
#include <vector>

import XboxLed.DeviceArrival;
import XboxLed.Gip;


using namespace std::chrono_literals;
using namespace XboxLed;

namespace {
/*------------------------------------------------------------------------------------------------------------------*/
/*//////// Global //////////////////////////////////////////////////////////////////////////////////////////////////*/
/*------------------------------------------------------------------------------------------------------------------*/
/* Types */
/*------------------------------------------------------------------------------------------------------------------*/
using Clock = std::chrono::steady_clock;

struct GuideButtonLedSetting {
  Gip::GuideButtonLedMode mode;
  std::uint8_t brightness;
};

struct ScheduledLedCommand {
  Clock::time_point dueTime;
  Gip::ControllerId controllerId;
};


/* Constants */
/*------------------------------------------------------------------------------------------------------------------*/
constexpr int EXIT_CODE_SUCCESS { 0 };
constexpr int EXIT_CODE_INVALID_ARGUMENTS { 2 };

// While a controller connects, the driver switches the LED on by itself at a moment we cannot observe.
// Repeating the command makes sure ours comes last.
constexpr std::array DELAYS_AFTER_ANNOUNCEMENT_TO_SEND_LED_COMMAND { 0ms, 1000ms, 3000ms };

constexpr std::chrono::milliseconds DELAY_BEFORE_RECONNECTING_TO_DRIVER { 5s };


/* Process */
/*------------------------------------------------------------------------------------------------------------------*/
[[nodiscard]] std::optional<GuideButtonLedSetting> ParseGuideButtonLedSetting(int argumentCount, char** arguments) {
  if (argumentCount < 2) return GuideButtonLedSetting { Gip::GuideButtonLedMode::OFF, 0 };

  const std::string_view brightnessText { arguments[1] };
  const char* const endOfText = brightnessText.data() + brightnessText.size();
  std::uint8_t brightness { 0 };
  const auto [endOfNumber, error] = std::from_chars(brightnessText.data(), endOfText, brightness);

  const bool isValidBrightness = error == std::errc {} && endOfNumber == endOfText && brightness <= Gip::MAXIMUM_GUIDE_BUTTON_LED_BRIGHTNESS;
  if (!isValidBrightness) return std::nullopt;

  return GuideButtonLedSetting { brightness == 0 ? Gip::GuideButtonLedMode::OFF : Gip::GuideButtonLedMode::ON, brightness };
}

[[nodiscard]] bool IsAnotherInstanceAlreadyRunning() {
  // The mutex handle is never closed: it must live exactly as long as the process.
  ::CreateMutexW(nullptr, FALSE, L"Local\\XboxLed.SingleInstance");
  return ::GetLastError() == ERROR_ALREADY_EXISTS;
}

//! Tells Windows that this process is never urgent: lowest CPU priority plus "efficiency mode", which prefers efficiency cores and low clock speeds.
void RunAsLowPriorityBackgroundProcess() {
  ::SetPriorityClass(::GetCurrentProcess(), IDLE_PRIORITY_CLASS);

  PROCESS_POWER_THROTTLING_STATE efficiencyMode {};
  efficiencyMode.Version = PROCESS_POWER_THROTTLING_CURRENT_VERSION;
  efficiencyMode.ControlMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
  efficiencyMode.StateMask = PROCESS_POWER_THROTTLING_EXECUTION_SPEED;
  ::SetProcessInformation(::GetCurrentProcess(), ProcessPowerThrottling, &efficiencyMode, sizeof(efficiencyMode));
}


/* Scheduler */
/*------------------------------------------------------------------------------------------------------------------*/
void ScheduleLedCommandsForController(Gip::ControllerId controllerId, std::vector<ScheduledLedCommand>& scheduledLedCommands) {
  std::erase_if(scheduledLedCommands, [controllerId](const ScheduledLedCommand& command) { return command.controllerId == controllerId; });

  const Clock::time_point now = Clock::now();
  for (const std::chrono::milliseconds delay : DELAYS_AFTER_ANNOUNCEMENT_TO_SEND_LED_COMMAND) scheduledLedCommands.push_back({ now + delay, controllerId });
}

//! No timeout (wait forever) when nothing is scheduled, so an idle process never wakes up.
[[nodiscard]] std::optional<std::chrono::milliseconds> TimeUntilNextScheduledLedCommand(const std::vector<ScheduledLedCommand>& scheduledLedCommands) {
  if (scheduledLedCommands.empty()) return std::nullopt;

  const Clock::time_point earliestDueTime = std::ranges::min_element(scheduledLedCommands, {}, &ScheduledLedCommand::dueTime)->dueTime;
  return std::max(std::chrono::ceil<std::chrono::milliseconds>(earliestDueTime - Clock::now()), 0ms);
}

void SendDueLedCommands(Gip::DriverConnection& driverConnection, GuideButtonLedSetting ledSetting, std::vector<ScheduledLedCommand>& scheduledLedCommands) {
  const Clock::time_point now = Clock::now();
  const auto isDue = [now](const ScheduledLedCommand& command) { return command.dueTime <= now; };

  for (const ScheduledLedCommand& command : scheduledLedCommands) {
    if (isDue(command)) driverConnection.SetGuideButtonLed(command.controllerId, ledSetting.mode, ledSetting.brightness);
  }
  std::erase_if(scheduledLedCommands, isDue);
}


/* Worker */
/*------------------------------------------------------------------------------------------------------------------*/
//! Runs until the driver connection is lost (throws Gip::DriverConnectionLost).
[[noreturn]] void ApplyLedSettingToEveryConnectingController(Gip::DriverConnection& driverConnection, GuideButtonLedSetting ledSetting) {
  std::vector<ScheduledLedCommand> scheduledLedCommands;
  driverConnection.RequestAnnouncementFromAllConnectedControllers();

  for (;;) {
    // This loop also wakes up for every input packet (button and stick changes) because the driver offers no filter.
    // Keep the path for those packets as short as it is: one comparison.
    const std::optional<Gip::ReceivedPacket> packet = driverConnection.WaitForNextPacket(TimeUntilNextScheduledLedCommand(scheduledLedCommands));

    if (packet && packet->command == Gip::Command::CONTROLLER_ANNOUNCEMENT) ScheduleLedCommandsForController(packet->senderControllerId, scheduledLedCommands);
    if (!scheduledLedCommands.empty()) SendDueLedCommands(driverConnection, ledSetting, scheduledLedCommands);
  }
}
}


int main(int argumentCount, char** arguments) {
  const std::optional<GuideButtonLedSetting> ledSetting = ParseGuideButtonLedSetting(argumentCount, arguments);
  if (!ledSetting) return EXIT_CODE_INVALID_ARGUMENTS;
  if (IsAnotherInstanceAlreadyRunning()) return EXIT_CODE_SUCCESS;

  RunAsLowPriorityBackgroundProcess();

  const DeviceArrivalSignal deviceArrivalSignal;
  for (;;) {
    if (const std::unique_ptr<Gip::DriverConnection> driverConnection = Gip::DriverConnection::TryOpen()) {
      try {
        ApplyLedSettingToEveryConnectingController(*driverConnection, *ledSetting);
      }
      catch (const Gip::DriverConnectionLost&) {
        ::Sleep(static_cast<DWORD>(DELAY_BEFORE_RECONNECTING_TO_DRIVER.count()));
        continue;
      }
    }

    // The driver is not loaded, so no controller is connected. The next controller shows up as a device arrival.
    deviceArrivalSignal.WaitForNextDeviceArrival();
  }
}
