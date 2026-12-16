# Bluetooth

The radio's processor is a Bluetooth chip. Our firmware uses its own controller library for Bluetooth
LE, run from the main loop, so Bluetooth costs power only while an app uses it.

![The Bluetooth section of the menu](img/menu.png)

## The BLUETOOTH section

| Item | What it does |
| --- | --- |
| BLUETOOTH | ON keeps a link for paired phones and PCs, and brings it up at every start |
| BT PAIRING | Shows the radio's Bluetooth name, time left to pair and the PIN |
| ACTIVE LINKS | Shows the current BLE address, connection state, encryption and bond ID. |
| PAIRED DEVICES | Lists up to eight bonds seen by the radio. A > marks the active bond. |
| BLE COMPATIBILITY | Keeps the name and fixed address visible for Windows while Bluetooth is on. Off by default. |
| BLE SCAN | Devices around you, strongest first. `MENU` shows details, `1` switches active and passive, `0` clears |
| BT BEACON | Makes the radio a beacon: its name, an iBeacon or a web address. `MENU` turns it on and off, `UP` and `DOWN` set the interval |
| BT SERIAL | A terminal on the Bluetooth serial link. `MENU` types a line |
| BT CPS | Programming without the cable, from the web page's CPS or from CHIRP |
| BT INFO | The radio's Bluetooth address and what the chip can do |
| FIND HUB | A tracker signal Android phones nearby report. Off by default and experimental |

Each of these apps is on [Bluetooth apps](apps-bluetooth.md).

## Pairing

Select **MENU → BLUETOOTH → BT PAIRING** on the radio. Pick the name shown on the radio in Chrome, Edge or the
Baofeng UV5R Android app, then enter the six digits when prompted. On older firmware, switch Bluetooth off and on
to open the pairing window. If a client is connected, **MENU** confirms disconnection. The pairing window starts
once that link closes. **EXIT** cancels the prompt and keeps the link. Several devices can keep their bonds. The radio
handles one active control session at a time. If the operating system ends a pairing attempt, press **MENU** and use
the PIN shown for the new attempt.

The radio records bonds when pairing completes or when a previously paired device reconnects with encryption. The ID stays the same when the device changes its private BLE address. Pairing again can create another ID, and removing the bond on the phone leaves the historical entry on the radio. Use the arrow keys to switch between the connection, saved bonds and diagnostics.

The radio has a name of its own, set in MENU then SYSTEM then RADIO NAME, and each radio has its own
Bluetooth address.

If Chrome loses sight of a bonded radio after the pairing window closes, turn on **MENU → BLUETOOTH → BLE COMPATIBILITY**. With this mode enabled, nearby devices can see the radio's name and fixed address. The control link still requires an encrypted connection with a bonded client.

## While transmitting

With no phone or PC connected, the radio stops announcing itself while it transmits, because the bursts
could be heard in the transmitted audio. With a phone connected the link stays up, and some ticking can
remain.

## What Bluetooth is for

| Use | What you need |
| --- | --- |
| Programming from the web page, without the cable | BLUETOOTH on, or BT CPS, then the Tools tab |
| Programming with CHIRP, without the cable | BT CPS on the radio and `tools/ble_serial.py` on the PC |
| The remote control and screen mirror | BT SERIAL, then the web page's Remote tab |
| Installing and updating apps | BT SERIAL, then the Apps page |
| BITCHAT | The app, and Bluetooth on |

CHIRP over Bluetooth has been tested on a PC and in the emulator. The remote control, app installs and
reconnecting have been used on a radio with a PC; a phone has not been tried.

> Note: Bluetooth is off in the radio's menu until you turn it on, and an app that uses it turns it on
> while it runs. Paired-only is the default, so a new phone or PC has to pair first.
