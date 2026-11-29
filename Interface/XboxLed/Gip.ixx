module;

#include <windows.h>

#include <array>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <memory>
#include <optional>
#include <utility>


export module XboxLed.Gip;

import XboxLed.Win32Handle;


// GIP (Gaming Input Protocol) is the protocol of Xbox One / Series controllers on USB and the Xbox Wireless Adapter.
// Microsoft's driver xboxgip.sys exposes the device \\.\XboxGIP, which hands every packet of every controller to user
// mode and accepts packets to send, without administrator rights. The device is undocumented; the packet layout below
// is taken from the open-source Linux drivers (xone, xpad) and from SDL.
namespace XboxLed::Gip {
/*------------------------------------------------------------------------------------------------------------------*/
/*//////// Global //////////////////////////////////////////////////////////////////////////////////////////////////*/
/*------------------------------------------------------------------------------------------------------------------*/
/* Types */
/*------------------------------------------------------------------------------------------------------------------*/
#pragma pack(push, 1)
struct PacketHeader {
  std::uint64_t controllerId;
  std::uint8_t command;
  std::uint8_t flags;
  std::uint8_t sequenceNumber;
  std::uint8_t unknown1;
  std::uint32_t payloadLength;
  std::uint32_t unknown2;
};

struct GuideButtonLedPayload {
  std::uint8_t unknown;
  std::uint8_t mode;
  std::uint8_t brightness;
};

struct GuideButtonLedPacket {
  PacketHeader header;
  GuideButtonLedPayload payload;
};
#pragma pack(pop)

static_assert(sizeof(PacketHeader) == 20);


/* Constants */
/*------------------------------------------------------------------------------------------------------------------*/
//! Marks a packet as a protocol-level command. Without it the controller ignores LED commands.
constexpr std::uint8_t INTERNAL_COMMAND_FLAG { 0x20 };

constexpr DWORD IOCTL_REQUEST_ANNOUNCEMENT_FROM_ALL_CONTROLLERS { 0x40001CD0 };

constexpr std::size_t LARGEST_EXPECTED_PACKET_SIZE { 4096 };
}


export namespace XboxLed::Gip {
/*------------------------------------------------------------------------------------------------------------------*/
/*//////// Global Interface ////////////////////////////////////////////////////////////////////////////////////////*/
/*------------------------------------------------------------------------------------------------------------------*/
/* Types */
/*------------------------------------------------------------------------------------------------------------------*/
using ControllerId = std::uint64_t;

enum class Command : std::uint8_t {
  CONTROLLER_ANNOUNCEMENT = 0x02, // sent by a controller every time it connects
  GUIDE_BUTTON_LED = 0x0A,
};

enum class GuideButtonLedMode : std::uint8_t {
  OFF = 0x00,
  ON = 0x01,
  BLINK_FAST = 0x02,
  BLINK_NORMAL = 0x03,
  BLINK_SLOW = 0x04,
  FADE_SLOW = 0x08,
  FADE_FAST = 0x09,
};

struct ReceivedPacket {
  ControllerId senderControllerId;
  Command command;
};

//! Thrown when the driver stops answering, for example because it was unloaded.
struct DriverConnectionLost {};


/* Constants */
/*------------------------------------------------------------------------------------------------------------------*/
inline constexpr std::uint8_t MAXIMUM_GUIDE_BUTTON_LED_BRIGHTNESS { 50 };


class DriverConnection final {
  /*------------------------------------------------------------------------------------------------------------------*/
  /*//////// Public Interface ////////////////////////////////////////////////////////////////////////////////////////*/
  /*------------------------------------------------------------------------------------------------------------------*/
public:
  /* Constructors / Destructor */
  /*------------------------------------------------------------------------------------------------------------------*/
  DriverConnection(const DriverConnection&) = delete;
  DriverConnection(DriverConnection&&) = delete;
  ~DriverConnection() {
    if (!_isReadPending) return;

    // The kernel still writes into _readBuffer and _readOverlapped until the read has ended.
    ::CancelIoEx(_driverDevice.get(), &_readOverlapped);
    DWORD ignoredByteCount { 0 };
    ::GetOverlappedResult(_driverDevice.get(), &_readOverlapped, &ignoredByteCount, TRUE);
  }


  /* Operators */
  /*------------------------------------------------------------------------------------------------------------------*/
  DriverConnection& operator=(const DriverConnection&) = delete;
  DriverConnection& operator=(DriverConnection&&) = delete;


  /* Creators */
  /*------------------------------------------------------------------------------------------------------------------*/
  //! Returns nullptr while the driver is not loaded. Windows loads it only while at least one controller is connected.
  [[nodiscard]] static std::unique_ptr<DriverConnection> TryOpen() {
    const HANDLE driverDevice = ::CreateFileW(LR"(\\.\XboxGIP)", GENERIC_READ | GENERIC_WRITE, FILE_SHARE_READ | FILE_SHARE_WRITE, nullptr, OPEN_EXISTING,
      FILE_FLAG_OVERLAPPED, nullptr);
    if (driverDevice == INVALID_HANDLE_VALUE) return nullptr;

    std::unique_ptr<DriverConnection> connection { new DriverConnection(UniqueHandle { driverDevice }) };
    if (!connection->_readCompleted || !connection->_writeCompleted) return nullptr;
    return connection;
  }


  /* Controller */
  /*------------------------------------------------------------------------------------------------------------------*/
  //! Controllers announce themselves only once when they connect. This makes the already connected ones announce themselves again.
  void RequestAnnouncementFromAllConnectedControllers() {
    OVERLAPPED overlapped {};
    overlapped.hEvent = _writeCompleted.get();

    const BOOL hasCompletedImmediately = ::DeviceIoControl(_driverDevice.get(), IOCTL_REQUEST_ANNOUNCEMENT_FROM_ALL_CONTROLLERS, nullptr, 0, nullptr, 0, nullptr,
      &overlapped);
    if (!hasCompletedImmediately && !WaitForPendingOperation(overlapped)) throw DriverConnectionLost {};
  }

  //! Failure is ignored on purpose: it only means that the controller has disconnected in the meantime. A lost driver shows up in WaitForNextPacket().
  void SetGuideButtonLed(ControllerId controllerId, GuideButtonLedMode mode, std::uint8_t brightness) {
    GuideButtonLedPacket packet {};
    packet.header.controllerId = controllerId;
    packet.header.command = std::to_underlying(Command::GUIDE_BUTTON_LED);
    packet.header.flags = INTERNAL_COMMAND_FLAG;
    packet.header.sequenceNumber = _nextSequenceNumber++;
    packet.header.payloadLength = sizeof(packet.payload);
    packet.payload.mode = std::to_underlying(mode);
    packet.payload.brightness = brightness < MAXIMUM_GUIDE_BUTTON_LED_BRIGHTNESS ? brightness : MAXIMUM_GUIDE_BUTTON_LED_BRIGHTNESS;

    OVERLAPPED overlapped {};
    overlapped.hEvent = _writeCompleted.get();

    const BOOL hasCompletedImmediately = ::WriteFile(_driverDevice.get(), &packet, sizeof(packet), nullptr, &overlapped);
    if (!hasCompletedImmediately) WaitForPendingOperation(overlapped);
  }


  /* Read / Write */
  /*------------------------------------------------------------------------------------------------------------------*/
  //! Blocks without consuming CPU time until a packet arrives. Returns nullopt when the timeout elapses first; no timeout means wait forever.
  [[nodiscard]] std::optional<ReceivedPacket> WaitForNextPacket(std::optional<std::chrono::milliseconds> timeout) {
    DWORD receivedByteCount { 0 };

    if (!_isReadPending) {
      _readOverlapped = {};
      _readOverlapped.hEvent = _readCompleted.get();

      if (::ReadFile(_driverDevice.get(), _readBuffer.data(), static_cast<DWORD>(_readBuffer.size()), &receivedByteCount, &_readOverlapped))
        return ParseReceivedPacket(receivedByteCount);
      if (::GetLastError() != ERROR_IO_PENDING) throw DriverConnectionLost {};
      _isReadPending = true;
    }

    switch (::WaitForSingleObject(_readCompleted.get(), ToWaitMilliseconds(timeout))) {
      case WAIT_OBJECT_0: break;
      case WAIT_TIMEOUT:  return std::nullopt; // the read stays pending and is picked up by the next call
      default:            throw DriverConnectionLost {};
    }

    _isReadPending = false;
    if (!::GetOverlappedResult(_driverDevice.get(), &_readOverlapped, &receivedByteCount, FALSE)) throw DriverConnectionLost {};
    return ParseReceivedPacket(receivedByteCount);
  }


  /*------------------------------------------------------------------------------------------------------------------*/
  /*//////// Private Interface ///////////////////////////////////////////////////////////////////////////////////////*/
  /*------------------------------------------------------------------------------------------------------------------*/
private:
  /* Constructors / Destructor */
  /*------------------------------------------------------------------------------------------------------------------*/
  explicit DriverConnection(UniqueHandle driverDevice)
    : _driverDevice(std::move(driverDevice))
    , _readCompleted(CreateManualResetEvent())
    , _writeCompleted(CreateManualResetEvent()) {}


  /* Processor */
  /*------------------------------------------------------------------------------------------------------------------*/
  bool WaitForPendingOperation(OVERLAPPED& overlapped) const {
    if (::GetLastError() != ERROR_IO_PENDING) return false;

    DWORD ignoredByteCount { 0 };
    return ::GetOverlappedResult(_driverDevice.get(), &overlapped, &ignoredByteCount, TRUE) != FALSE;
  }

  [[nodiscard]] std::optional<ReceivedPacket> ParseReceivedPacket(DWORD receivedByteCount) const {
    if (receivedByteCount < sizeof(PacketHeader)) return std::nullopt;

    PacketHeader header;
    std::memcpy(&header, _readBuffer.data(), sizeof(header));
    return ReceivedPacket { header.controllerId, static_cast<Command>(header.command) };
  }


  /* Miscellaneous */
  /*------------------------------------------------------------------------------------------------------------------*/
  [[nodiscard]] static DWORD ToWaitMilliseconds(std::optional<std::chrono::milliseconds> timeout) {
    if (!timeout) return INFINITE;
    if (*timeout <= std::chrono::milliseconds::zero()) return 0;

    const std::chrono::milliseconds longestFiniteWait { INFINITE - 1 };
    return static_cast<DWORD>((*timeout < longestFiniteWait ? *timeout : longestFiniteWait).count());
  }


  /* Variables */
  /*------------------------------------------------------------------------------------------------------------------*/
  UniqueHandle _driverDevice;
  UniqueHandle _readCompleted;
  UniqueHandle _writeCompleted;

  OVERLAPPED _readOverlapped {};
  bool _isReadPending { false };
  std::array<std::uint8_t, LARGEST_EXPECTED_PACKET_SIZE> _readBuffer {};

  std::uint8_t _nextSequenceNumber { 1 };
};
}
