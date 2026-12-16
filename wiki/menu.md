# The menu

`MENU` opens the section list. Items have unique global numbers by default, including inside each section. **System → Menu numbering → By section** starts every section at `01`. **A/B** switches between sections and **All items**.

Type the number shown beside an item to select it, then press `MENU` to open it. If the number could be the start of a longer one, the radio briefly waits for another digit. You can also enter a leading zero or confirm a shorter number with `MENU`. Lists with over 99 items use three digits.

A menu left alone closes after the time set in MENU EXIT. Hold the flashlight key on any page to see what
the menu's keys do; `EXIT` goes back. [Keys and shortcuts](keys.md) has that page for every screen.

In the default **Menu v2**, press `MENU` on a setting to open a screen with its name, value and help in the radio's language. Use the arrows to change the value, `MENU` to confirm or finish editing and `EXIT` to return to the list. Settings such as volume still take effect as you change them. Choose **DISPLAY → MENU VERSION → V1 CLASSIC** to edit values on the list.

## DISPLAY

Here you can set the backlight, VFO icon style, signal readings, language and startup screen. **Mic Meter** shows microphone level in place of the S-meter during transmission. Battery calibration and **TOT Sound** are in **System**.

## CHANNEL

What a channel keeps. SAVE CH writes the current VFO settings into the memory channel.

Since SQ3A 1.0.29, in MR mode press `MENU` to save each SHIFT or OFFSET edit to that channel.
`EXIT` cancels the current edit. For SR3PO enter `7600` (kHz) for OFFSET and select minus for
SHIFT. This gives 439.200 MHz RX and 431.600 MHz TX. Existing memories need no change if correct.

| Item | Values | What it does |
| --- | --- | --- |
| FREQUENCY | a frequency | `UP` and `DOWN` step, or type six digits. `MENU` accepts |
| CH NAME | text | The channel's name, typed on the keypad. `MENU` saves it to the channel |
| RX TONE | OFF, a CTCSS or DCS tone | The tone the receiver opens on |
| TX TONE | OFF, a CTCSS or DCS tone | The tone sent while transmitting |
| SHIFT | OFF, +, - | Repeater shift. A receive-only channel shows RX ONLY |
| OFFSET | 0 to 99.9 MHz | The shift amount, 100 kHz a step |
| TX POWER | HIGH, LOW, OFF | The radio's calibration holds the levels for each band |
| BANDWIDTH | WIDE, NARROW, BROADCAST | BROADCAST appears between 64 and 108 MHz only |
| MODULATION | AUTO, FM, AM, USB, and modes from apps | AUTO is AM on airband and FM everywhere else. USB is receive only |
| STEP | 2.5 to 100 kHz | In USB the steps are a 25th of that, 0.1 to 4 kHz |
| SQUELCH | 0 to 9 | Each side has its own, kept with that side |
| ZONE | ALL, or a zone's name | UP, DOWN and the channel scan stay in the zone. Each side has its own |
| SCAN ADD | on, off | Ordinary scan skips channels marked off, even in an empty scan zone. Multiwatch skips them by default. To include one, press `F`, `MENU`, `*` in Multiwatch, mark the individual channel with `MENU` and save with `#`. |
| SAVE CH | | Writes the VFO's settings to the channel |
| DEL CH | | Deletes the channel |

An app can add a mode to MODULATION. With the P25 and NXDN apps installed the list gains RX-P25 and
NXDN48, and the main screen then decodes that voice on its frequency. APRS can be a mode too, and the
main screen then shows the stations it hears.

On the main screen, tap **V/M** to cycle through **VFO → all channels → zone → VFO**. The radio skips zone mode when no zone contains a channel. In channel mode, the default short press of `*` moves to the next zone. All channels follow the last zone. An active scan continues in the new zone. Hold the star key to lock or unlock the keypad.

The arrows and ordinary scan stay within the selected zone. While idle or scanning, the display alternates between the frequency and the zone name, marked with **Z**. Active reception or transmission shows the frequency. Multiwatch scan sources are configured separately.

## SCAN

| Item | Values | What it does |
| --- | --- | --- |
| A/B | A, B | Which side is selected, and which side the next keys act on |
| MEMORY | VFO, MEMORY | Switches between the radio's own VFO and its memory channels |
| WATCH MODE | SINGLE VFO, SINGLE WATCH, DUAL WATCH, MULTIWATCH VFO-B | SINGLE VFO shows only the selected side. DUAL WATCH also checks the other side while the selected one is quiet. MULTIWATCH scans the B list when A is selected and uses ordinary dual watch when B is selected. EXIT on A pauses or resumes the list. |
| MW FAST | on, off | Skips clearly quiet B channels after a short signal measurement. Possible signals and receive tones keep the usual listening time. Off by default. |
| MW RETURN CH | LAST HEARD, ASSIGNED VFO-B | Selects the channel shown on B when Multiwatch resumes after the countdown, on returning to A, or on manual resume. PTT-B uses the channel shown on B. The VFO-B assignment is used if there is no eligible last heard channel. |
| MW SKIP TIME | 1–30 minutes | UP skips the frequency of a B signal for the chosen time (default 3 minutes). DOWN skips it until restart. |
| SCAN | | Starts scanning: the VFO over the scan range, or the channels marked for it |
| SCAN MODE | TIME, CARRIER, SEARCH | How the scan resumes: 5 seconds after a signal, 2 seconds after it goes, or not at all |
| SCAN FROM | a frequency | The bottom of the VFO scan range |
| SCAN TO | a frequency | The top of the VFO scan range |
| TONE SCAN | | Finds the CTCSS or DCS tone a signal carries |
| TSCAN SAVE | RX+TX, RX, TX | Where the tone found goes |

Zones are groups of channels, set up in the web page's [CPS](computer.md). A channel typed by number still
works from outside the zone. The line under the channel shows its number and the zone's name.

The scan range is 400 to 470 MHz until you change it. The scan stays inside 18 to 660 MHz.

## TRANSMIT

| Item | Values | What it does |
| --- | --- | --- |
| TX TIMEOUT | OFF, 15 to 180 s | Cuts the transmitter after this long. The last ten seconds say `TX ENDS IN 9S` and the red LED blinks |
| BUSY LOCK | ON, OFF | Refuses to transmit on a busy VFO frequency |
| ROGER | ON, OFF | The roger beep at the end of a transmission |
| TAIL ELIM | ON, OFF | The tone that closes the other radio's squelch |
| RPT TAIL | 0 to 1000 ms | How long the transmitter stays on after the tail |
| PTT ID | OFF, BOT, EOT, BOTH | Sends the DTMF ID at the start, the end or both |
| SIDETONE | OFF, KEYS, ID, BOTH | Plays the DTMF tones you send on the speaker |
| VOX | ON, OFF | Transmits when the microphone hears you |
| VOX LEVEL | 1 to 9 | How loud that has to be |
| VOX DELAY | 500 to 2000 ms | How long it waits after you stop |
| MIC GAIN | -15 to +15 | How loud your voice is sent. 0 is the radio's calibrated level, and a step is about 0.5 dB |
| MIC COMPRESSOR | ON, OFF | Mild voice compression during transmission |

Transmit is also guarded by the radio's calibration and by the band lock. When PTT is refused, the
bottom line says why: `NO TX: NOT HAM BAND`, `RX ONLY CHANNEL`, `NO TX IN AM`, `NO TX: BUSY`,
`TX TIME OUT`, `TX LOCKED`, `NO TX PATH HERE` or `NO TX: NO CALIB`.

## APPS

One row per app in the radio, the radio's own apps first. `MENU` opens the selected one. `EXIT` held on
an app that came from the external flash asks whether to delete it, and `MENU` does it. [Apps](apps.md)
describes them.

## BLUETOOTH

BLUETOOTH (ON or OFF) comes first: it keeps a link for paired phones and PCs and brings it up at every
start. Then the Bluetooth apps. [Bluetooth](bluetooth.md) has the detail.

## SYSTEM

| Item | Values | What it does |
| --- | --- | --- |
| VOLUME | 0 to 15 | The receiver's audio level |
| RX LEVELING | ON, OFF | Attenuates loud FM speech during reception |
| BEEP | ON, OFF | The key beep |
| KEY SOUND | TONE, CLICK | The sound used for key presses when BEEP is on |
| AM FIX | ON, OFF | Holds the gain where AM does not distort, as airband does |
| DTMF RX | ON, OFF | Decoding of received DTMF tones |
| DTMF HOLD | 3 to 10 s | How long received digits stay on the screen |
| BACKLIGHT | ALWAYS, 5S, 10S, 15S, 20S, 30S, 1 MIN, 2 MIN, 3 MIN | Time the screen stays lit after activity. Sleep can blank it sooner. The first key press can wake the screen. |
| SHOW A AS | NAME, FREQ, NUMBER | What side A shows for a channel |
| SHOW B AS | NAME, FREQ, NUMBER | The same for side B |
| S-METER, S-METER RATE | S and/or dBm, live or 100–1000 ms | The signal reading and averaging window |
| BATTERY | ICON, PERCENT, VOLTS | What the status bar shows |
| BATTERY CAL | SET CURRENT 100%, ENTER PERCENT, RESET SCALE | Calibrates the battery percentage display. Enter the current charge with the keypad and confirm with MENU. RESET SCALE clears both references. |
| BAT SAVE | OFF, 1:1, 1:2, 1:4 | After ten seconds idle the receiver listens 100 ms, then rests for n times that |
| SLEEP | OFF, 1 to 30 min, 1 and 2 hours | Blanks the screen and checks for calls at longer intervals after the chosen idle time |
| CHG SLEEP | ON, OFF | OFF: the radio does not sleep by itself while it charges |
| AWAKE LED | OFF, LED, BACKLIGHT, LED+BACKLIGHT | Flashes the green LED, the backlight or both in standby. Backlight flashes begin after the screen times out, with the LCD blank. |
| LED INTERVAL | 1–60 s | Time between standby flashes and low-battery warnings. Defaults to 5 s. |
| LOW BATTERY LED | OFF, ON | Flashes red twice per interval when the battery is low and the radio is in standby without detected charging. Defaults to off. |
| SLEEP NOW | | Sleeps once the keys are let go and the radio is idle |
| AUTO LOCK | ON, OFF | Locks the keys by itself after a while |
| LOCK PTT | ON, OFF | The key lock holds PTT too |
| BUTTON MAP | | Assigns actions to key gestures |
| MENU EXIT | 5 to 60 s | How long the menu waits for a key |
| MENU VERSION | V1, V2 | Classic menu or editing with descriptions |
| LANGUAGE | ENGLISH, POLSKI | The radio's display language |
| RADIO NAME | text | The name other radios and phones see |
| BOOT SCREEN | TEXT, PICTURE | Shows the name and battery or a startup picture |
| TASK MANAGER | | Memory, flash, what is running and the apps |

### Battery save and sleep {#battery-save-and-sleep}

**BAT SAVE** starts after about 10 seconds of idle time on the main screen. The receiver listens for 100 ms, then rests for 100, 200 or 400 ms in modes 1:1, 1:2 and 1:4 respectively. These give nominal listen shares of 50%, 33% and 20%. The receiver can miss a short call or clip the start of speech during a pause. When the signal opens the squelch, reception continues until the call ends. Dual Watch alternates between A and B during these windows. Ordinary scans and active Multiwatch take priority over battery-save pauses. Overall energy use also depends on the screen, Bluetooth, audio and transmitting.

**SLEEP** blanks the screen after the chosen idle time. The backlight flashes in the final 10 seconds before automatic sleep. **SLEEP NOW** skips that countdown. While asleep, the red LED flashes every 5 seconds and an available receiver rests for about 3 seconds, then listens for about 200 ms. Multiwatch pauses. Apps that use the receiver, such as FM radio, can keep it running. A signal that opens the squelch, a key press, PTT or connecting the charger wakes the radio. The first key press only wakes it. After a signal wakes it, it can go back to sleep after about 15 quiet seconds. With **CHG SLEEP** off, detected charging keeps the radio awake. **BACKLIGHT** has its own timer, so the screen can go dark while reception continues.

A radio woken from sleep shows nothing until a key is pressed; the key that wakes it does nothing else.
A signal that opens the squelch, PTT and the charger being plugged in also wake it.

### The hidden items

Switch the radio on with `=` held and the menu opens at three more items at the end of SYSTEM: REGION,
TX LOCK and PC INSTALL. They go again when the menu is left. [The hidden menu](hidden.md) has the values
and what each one does.

## BUTTON MAP

A page of its own under SYSTEM. It sets what these do on the main screen: `=` pressed, `=` pressed
twice, `=` held, the flashlight key pressed, and `A/B`, `V/M` and `MENU` held. The choices are the
actions and every app in the radio. [Keys and shortcuts](keys.md) lists them.

## ABOUT

The first page has ABOUT at the bottom. Look for **SQ3A-** followed by the release number or short
commit ID. The same page shows the full build ID, UTC build date and time, and radio variant. The
SOFTWARE page shows the SQ3A contact and the Open-UV5R-Mini release the fork started from.
The third page displays one QR code at a time for the project website or Buy Me a Coffee.

| Key | What it does |
| --- | --- |
| DOWN / UP | Move between the radio, software and QR pages |
| EXIT | Return to the menu |
| `1` | On pages 1–2 opens SYSTEM INFO. On page 3 shows the project website QR code |
| `2` | On page 3 shows the Buy Me a Coffee QR code |
| `*` | Restarts into the processor's ROM USB mode, for a flash backup or recovery |

The ROM mode needs the three pads inside the radio; the K1 plug carries only one of the two data lines.
