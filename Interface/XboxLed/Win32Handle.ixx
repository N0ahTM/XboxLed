module;

#include <windows.h>

#include <memory>


export module XboxLed.Win32Handle;


namespace XboxLed {
struct HandleCloser {
  void operator()(HANDLE handle) const noexcept { ::CloseHandle(handle); }
};
}


export namespace XboxLed {
/*------------------------------------------------------------------------------------------------------------------*/
/*//////// Global Interface ////////////////////////////////////////////////////////////////////////////////////////*/
/*------------------------------------------------------------------------------------------------------------------*/
/* Types */
/*------------------------------------------------------------------------------------------------------------------*/
//! Owns a kernel handle and closes it on destruction. Empty (nullptr) means "no handle".
using UniqueHandle = std::unique_ptr<void, HandleCloser>;


/* Creators */
/*------------------------------------------------------------------------------------------------------------------*/
[[nodiscard]] UniqueHandle CreateManualResetEvent() { return UniqueHandle { ::CreateEventW(nullptr, TRUE, FALSE, nullptr) }; }

[[nodiscard]] UniqueHandle CreateAutoResetEvent() { return UniqueHandle { ::CreateEventW(nullptr, FALSE, FALSE, nullptr) }; }
}
