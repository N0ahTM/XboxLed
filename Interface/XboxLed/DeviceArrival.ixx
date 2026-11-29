module;

#include <windows.h>

#include <cfgmgr32.h>


export module XboxLed.DeviceArrival;

import XboxLed.Win32Handle;


export namespace XboxLed {
//! Lets a thread sleep, without any polling, until Windows reports that some device was connected to the computer.
class DeviceArrivalSignal final {
  /*------------------------------------------------------------------------------------------------------------------*/
  /*//////// Public Interface ////////////////////////////////////////////////////////////////////////////////////////*/
  /*------------------------------------------------------------------------------------------------------------------*/
public:
  /* Constructors / Destructor */
  /*------------------------------------------------------------------------------------------------------------------*/
  DeviceArrivalSignal()
    : _deviceArrived(CreateAutoResetEvent()) {
    CM_NOTIFY_FILTER allDeviceInterfaces {};
    allDeviceInterfaces.cbSize = sizeof(allDeviceInterfaces);
    allDeviceInterfaces.FilterType = CM_NOTIFY_FILTER_TYPE_DEVICEINTERFACE;
    allDeviceInterfaces.Flags = CM_NOTIFY_FILTER_FLAG_ALL_INTERFACE_CLASSES;

    const CONFIGRET result = ::CM_Register_Notification(&allDeviceInterfaces, _deviceArrived.get(), &DeviceArrivalSignal::OnDeviceInterfaceEvent,
      &_notificationRegistration);
    if (result != CR_SUCCESS) _notificationRegistration = nullptr;
  }
  DeviceArrivalSignal(const DeviceArrivalSignal&) = delete;
  DeviceArrivalSignal(DeviceArrivalSignal&&) = delete;
  ~DeviceArrivalSignal() {
    if (_notificationRegistration) ::CM_Unregister_Notification(_notificationRegistration);
  }


  /* Operators */
  /*------------------------------------------------------------------------------------------------------------------*/
  DeviceArrivalSignal& operator=(const DeviceArrivalSignal&) = delete;
  DeviceArrivalSignal& operator=(DeviceArrivalSignal&&) = delete;


  /* Controller */
  /*------------------------------------------------------------------------------------------------------------------*/
  //! An arrival that happened since the previous call is remembered and returns immediately.
  void WaitForNextDeviceArrival() const {
    ::WaitForSingleObject(_deviceArrived.get(), _notificationRegistration ? INFINITE : POLLING_INTERVAL_IF_NOTIFICATIONS_ARE_UNAVAILABLE_MS);
  }


  /*------------------------------------------------------------------------------------------------------------------*/
  /*//////// Private Interface ///////////////////////////////////////////////////////////////////////////////////////*/
  /*------------------------------------------------------------------------------------------------------------------*/
private:
  /* Events */
  /*------------------------------------------------------------------------------------------------------------------*/
  static DWORD CALLBACK OnDeviceInterfaceEvent(HCMNOTIFICATION, void* deviceArrivedEvent, CM_NOTIFY_ACTION action, CM_NOTIFY_EVENT_DATA*, DWORD) {
    if (action == CM_NOTIFY_ACTION_DEVICEINTERFACEARRIVAL) ::SetEvent(deviceArrivedEvent);
    return ERROR_SUCCESS;
  }


  /* Variables */
  /*------------------------------------------------------------------------------------------------------------------*/
  static constexpr DWORD POLLING_INTERVAL_IF_NOTIFICATIONS_ARE_UNAVAILABLE_MS { 10'000 };

  UniqueHandle _deviceArrived;

  HCMNOTIFICATION _notificationRegistration { nullptr };
};
}
