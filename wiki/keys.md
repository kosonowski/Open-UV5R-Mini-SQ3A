# Keys and shortcuts

Every key was checked on a radio when the firmware started, with KEY TEST then each key pressed. The
codes are in `src/driver/keyboard.h` and the actions in `src/app/keys.h`.

## The keypad

| Key | Pressed | Held (about half a second) |
| --- | --- | --- |
| `MENU` | open the menu; in the menu, edit and confirm; in frequency entry, accept | Quick Menu, or the action set in BUTTON MAP |
| `UP` and `DOWN` | step up and down; move in the menu | the action set in BUTTON MAP |
| `EXIT` | cancel an entry; leave the menu | |
| `*` | Next zone by default. In VFO mode or with no zones, changes bandwidth. The short press is configurable in Button Map. | key lock |
| `#` | the F key: a tap turns it on and off | scan |
| `A/B` | side A or B | opens the watch mode picker |
| `V/M` | Cycle through VFO, all channels and zone mode | opens the live S-units and dBm view |
| `=` | double-press for the scan list | monitor while held |
| Flashlight | steady, flash every 5 s, every 3 s, every 1 s, off. The button map sets the main-screen action. | the key help page for where you are |
| `0` to `9` | frequency entry, or letters in a text field | the shortcuts below, or a character |
| PTT-A and PTT-B | transmit on A and on B | |

These are the initial assignments, including when switching from factory firmware. Change them in **MENU → SYSTEM → BUTTON MAP**. Updates keep saved assignments.

In the Signal Level view, **UP** enables and narrows the zoom ruler. **DOWN** widens or hides it. **MENU** uses the current reading as its reference, and **EXIT** returns to the VFO.

On the main screen, tap **# (F)** and hold **A/B** to toggle **VFO Focus**. The large panel shows the VFO receiving or transmitting, or the selected VFO when idle. Dual Watch and Multiwatch continue running.

While browsing the menu, **A/B** switches between categories and **ALL ITEMS**. Type the number next to an item and press **MENU** to open it. On the **About** screen, use the arrows to reach each QR code on its own page.

## Quick Menu

Hold and release **MENU** on the main screen. Press `1`–`9` or `0` to open the assigned setting or app. To change a shortcut, highlight its number with the arrow keys, press `#`, then select a menu item with **MENU**. `*` clears the highlighted shortcut. Pressing an empty number opens the picker.

The initial shortcuts from `1` to `8` open the scan list, watch mode, squelch, volume, daylight display, backlight, S-meter settings and battery. `9` and `0` are free for your own assignments.

If holding **MENU** has a different action, open **MENU → SYSTEM → QUICK MENU**. Use **BUTTON MAP** to restore the gesture if needed.

## Frequency entry

Type six digits, MHz then kHz. `145520` is 145.520 MHz. `*` works as the point after one to four digits
of MHz, so `1296*5` and `MENU` is 1296.500 MHz. `UP` and `DOWN` step by the step size, and MENU accepts.

The receiver tunes 18 to 660 MHz and 840 to 1300 MHz, which is what the radio chip covers. UP and DOWN
step over the gap. Above 660 MHz the 400 to 520 MHz front end is all there is, so only strong signals are
heard, and the radio never transmits there. Frequencies from 1000 MHz cannot be saved: the channel and
VFO records hold eight digits.

## The F key

`#` is the function key, as on the UV-K5's open firmware. A tap turns it on, shown as a yellow `F` at
the left of the top bar, and the next key does its second job. F goes off after that key on every screen.
In an app, F then `UP` or `DOWN` stands for the app's `#` and `*`.

## Held keys

These work on the main screen. A key with a held job acts when it is let go.

| Hold | What happens |
| --- | --- |
| `1` | next step size |
| `2` | switch side A and B |
| `3` | VFO and channel mode |
| `4` | signal meter |
| `5` | spectrum |
| `6` | transmit power |
| `7` | VOX on and off (F then `7` only) |
| `8` | watch mode: single VFO, single watch, dual watch |
| `9` | monitor |
| `0` | FM radio |
| `*` | key lock |
| `#` | scan |

F then `UP` or `DOWN` changes the squelch of the selected side. F then `A/B` swaps the receive and
transmit frequencies and tones, and again puts them back. F then `V/M` puts the channel into the VFO to
tune it. F then `4` opens FREQ COPY when that app is installed. F then `*` starts the tone scan.

## What the keys do while scanning

Scanning stops on a signal. `0` skips that channel or frequency until the radio is switched off, and `1`
takes all the skips back. `EXIT` stops the scan and goes back where it started. Any other key stops it
on what it found. `UP` and `DOWN` turn the scan round.

## The key help page

Hold the flashlight key for about half a second and the screen shows a table of the keys and what they do where
you are. `UP` and `DOWN` move by one page and `EXIT` goes back. It works on the main screen, in the menu and
ABOUT, in any app, and while the keys are locked.

The first page of main-screen help lists all seven Button Map assignments. Press its number from `1` to `7`, choose an action with the arrows and accept with **MENU**. **EXIT** cancels the edit. From the help list, **MENU** opens the full Button Map.

| Where you were | What the page lists |
| --- | --- |
| Main screen | the shortcuts: the held digits, `F` and a key, `*` and `#`, and the scan keys |
| Menu and ABOUT | `UP` and `DOWN`, item numbers, `MENU`, `EXIT`, `EXIT` held, `#` and the flashlight key itself |
| An app | the app's own lines, up to 21 characters a line, then `# TAP F ON/OFF` and `LAMP LIGHT` |

The app's lines come with the app, so the ones built into the radio and the ones installed from the Apps
page each say what their keys are ([Apps](apps.md) repeats them for reading away from the radio). An app
that supplies no lines shows only its name. A press of the flashlight key still works as the light.

## Monitor and the 1750 Hz tone

`=` is the side key. Its press, double press and hold actions are set in MENU then SYSTEM then BUTTON
MAP. The hold action is MONITOR by default: the squelch stays open while `=` is held, and on a key with
MONITOR set to a press it stays open until pressed again. While transmitting, `=` held sends the 1750 Hz
tone burst.

## Key lock

Hold `*` for a second, and again to unlock. MENU then SYSTEM then LOCK PTT makes the lock hold PTT as well. AUTO LOCK does
it by itself after a while.

## Typing text

Every text field types the same way, as on an old phone: a channel name, the radio's name, an APRS call
sign, a Bluetooth serial line. The typing service is `src/ui/textentry.c`.

| Key | In a text field |
| --- | --- |
| `2` to `9` | letters, as on a phone: `2` is A B C 2, `7` is P Q R S 7. Press again within a second for the next one |
| `0` | space, then 0 |
| `1` | marks: `. - / , ? ! ' + # * ( )` |
| `#` | letters and numbers switch. A field starts in letters (`ABC` shows) |
| `*` | delete the last character |
| `UP` and `DOWN` | change the last character through what the field allows |
| `MENU` | done: save or send |
| `EXIT` | cancel |

A field offers only what it can hold. A call sign takes capitals, digits and `-`; a channel name also
takes a space and `. / + # * ( )`. While typing, `#` is the field's own F key, not the radio's.

![Typing a channel name on the keypad](img/menu_name.png)

## At power-on

| Keys held | What happens |
| --- | --- |
| `=` | the menu opens at the hidden items: REGION, TX LOCK and PC INSTALL ([The hidden menu](hidden.md)) |
| PTT-A + `=` | the cable update mode, for flashing |
| `A/B`, `V/M` or the flashlight key | KEY TEST, in builds with `ENABLE_KEYTEST=1` |

## The button map

MENU then SYSTEM then BUTTON MAP sets what eight key gestures do on the main screen: `=` pressed, `=`
pressed twice, `=` held, the flashlight and star keys pressed, and `A/B`, `V/M` and `MENU` held. The choices are
the actions (MONITOR, SCAN, A/B, VFO/MR, W/N, POWER, LAMP, WATCH MODE MENU, NEXT WATCH MODE, KEY LOCK, SQUELCH +, SQUELCH -,
REVERSE, CH TO VFO) and every app in the radio. A key held with nothing set works as a press. An app that
was deleted shows as NO SUCH APP.

Assign **NEXT ZONE** to a gesture to cycle through channel zones. The shortcut works in channel mode, including while scanning.

Assign **WATCH MODE MENU** to **A/B HOLD** to open the list with a long press. The current mode has an asterisk. Use
the arrows to select, `MENU` to confirm and `EXIT` to cancel. Assign **NEXT WATCH MODE** to cycle directly through
**Single VFO → Single Watch → Dual Watch → Multiwatch VFO-B → Single VFO**. A short press of `A/B` still changes sides.
