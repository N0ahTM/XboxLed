# XboxLed

[![Build](https://github.com/N0ahTM/XboxLed/actions/workflows/build.yml/badge.svg)](https://github.com/N0ahTM/XboxLed/actions/workflows/build.yml)
[![CodeQL](https://github.com/N0ahTM/XboxLed/actions/workflows/codeql.yml/badge.svg)](https://github.com/N0ahTM/XboxLed/actions/workflows/codeql.yml)
[![GitHub release (latest by date)](https://img.shields.io/github/v/release/N0ahTM/XboxLed)](https://github.com/N0ahTM/XboxLed/releases/latest)
[![Downloads](https://img.shields.io/github/downloads/N0ahTM/XboxLed/total?label=downloads)](https://github.com/N0ahTM/XboxLed/releases)
[![License](https://img.shields.io/github/license/N0ahTM/XboxLed)](LICENSE)
[![C++](https://img.shields.io/badge/C%2B%2B-23-00599C?logo=c%2B%2B)](https://en.cppreference.com/)

XboxLed switches the glowing Xbox button of your controller off, or dims it, as soon as the controller connects to a Windows PC. It needs no Steam, no Xbox Accessories app, no Microsoft account, no custom driver and no administrator rights.

![A controller whose glowing centre button fades out](docs/assets/led-off.svg)

## Quick Start

1. Download `XboxLed-<version>-Setup.exe` from the [latest release](https://github.com/N0ahTM/XboxLed/releases/latest).
2. Run it and keep **Start XboxLed when I sign in to Windows** ticked.
3. Connect a controller. The button lights up for a moment and then goes dark.

Requires Windows 10 or 11 (x64) and an Xbox One or Xbox Series controller connected by USB cable or Xbox Wireless Adapter.

The setup is not code-signed, so Windows SmartScreen may warn on the first start. A portable `XboxLed-<version>-x64.zip` is available as well; check either download against `SHA256SUMS.txt`.

## Options

XboxLed takes one optional argument, the brightness of the button:

```powershell
xboxled        # LED off
xboxled 5      # LED on, dimmed (range 1 to 50, the controller's default is about 20)
```

To make a dimmed setting permanent, append the number to the `XboxLed` value under `HKCU\Software\Microsoft\Windows\CurrentVersion\Run`.

Only one instance runs per user. A second start exits immediately.

## How it works

Xbox One and Series controllers speak GIP (Gaming Input Protocol) over USB and the Xbox Wireless Adapter. Microsoft's own driver `xboxgip.sys` exposes the device `\\.\XboxGIP`, which hands every controller packet to user mode and accepts packets to send. XboxLed waits there for a controller's announcement and answers with the LED command:

| Bytes | Field | Value |
| --- | --- | --- |
| 0-7 | Controller ID | taken from the announcement |
| 8 | Command | `0x0A` (guide button LED) |
| 9 | Flags | `0x20` (internal command) |
| 10 | Sequence number | counts up |
| 12-15 | Payload length | `3` |
| 20 | Unknown | `0x00` |
| 21 | Mode | `0x00` off, `0x01` on |
| 22 | Brightness | `0` to `50` |

The process sleeps until the driver delivers a packet or, while no controller is connected, until Windows reports a new device. It runs at idle priority in efficiency mode and uses well under 1 MB of private memory.

## Limitations

- The LED lights up briefly on every connect. The controller switches it on before the PC can say anything.
- Bluetooth is not supported. Bluetooth controllers do not go through `xboxgip.sys`.
- `\\.\XboxGIP` is undocumented. A Windows update can change or remove it.
- The process wakes up for every input packet, because the driver offers no filter. The work per packet is a single comparison.
- Tested with an Xbox Series controller over USB on Windows 11 x64. The Xbox Wireless Adapter, sleep and resume, and ARM64 are untested.

## Build from source

Requires Visual Studio 2026 with the C++ desktop workload and CMake 4.2 or newer.

```powershell
cmake --preset windows-x64
cmake --build --preset release-x64
```

The executable is written to `build\x64\Release\xboxled.exe`. To install that build for your user and register it for autostart:

```powershell
.\scripts\Install-Autostart.ps1 -Brightness 0
```

The installer is built with [Inno Setup 6](https://jrsoftware.org/isinfo.php):

```powershell
ISCC /DAppVersion=0.1.0 Installer\XboxLed.iss
```

The source follows the formatting in [.clang-format](.clang-format) (clang-format 23).

## Uninstall

Use **Settings > Apps > Installed apps > XboxLed**, or run `.\scripts\Uninstall-Autostart.ps1` if you installed with the script. The LED turns on again the next time a controller connects.

## Credits

The packet layout comes from the open-source Linux drivers [xone](https://github.com/medusalix/xone) and [xpad](https://github.com/paroj/xpad) and from [SDL](https://github.com/libsdl-org/SDL).

## License

[MIT](LICENSE).

XboxLed is not affiliated with or endorsed by Microsoft. Xbox is a trademark of the Microsoft group of companies.
