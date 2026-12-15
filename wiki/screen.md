# The main screen

The radio always shows both sides at once, A and B, each with its own VFO or channel. Everything you
need while listening is on this one screen.

![The main screen in VFO mode, with A on 146.520 MHz](img/main_idle.png)

The top bar shows **MW** when A is selected in Multiwatch mode. Pausing manually dims the badge. The elapsed receive time for either VFO appears beside it in **MM:SS**. The bottom line still shows which side is receiving or the countdown to resuming the scan. Selecting B shows **DW** during Dual Watch.

## One side

Each side is drawn as a block. From the top:

| Part | What it shows |
| --- | --- |
| Badge | `A` or `B`, and which one is selected |
| Channel label | the channel name if the channel has one, or the frequency |
| Frequency | the receive frequency, small under the name |
| Receive and transmit icons | A green Y-shaped antenna during reception and a red antenna with waves during transmission |
| S-meter | the signal strength as bars |
| Tags | `FM` or `AM`, `W` or `N` or `WFM`, the power bars, the repeater shift, and `CTC` or `DCS` when a tone is set |

A channel name too long for one line goes on two.

During a repeater transmission, the transmitting side shows the repeater input frequency. In channel name or number view, the small row shows that frequency with a `TX` label. The receive frequency returns when transmission ends.

In Multiwatch, the tags under the large B channel name describe that channel. The small row above it shows the memory being scanned.

![A long channel name on B](img/main_names_rx.png)

## The LEDs

The green LED is on while a signal is open and the red one while the radio transmits. A sleeping radio
flashes the red LED every 5 s. With AWAKE LED on, an awake radio flashes the green one every 5 s.

## The status bar

The bar across the top holds the state of the radio: volume, squelch, dual watch, scan, the lamp, a
warning triangle when the external flash does not answer, and the battery. The battery can be an icon,
a percentage or volts; MENU then SYSTEM then BATTERY picks which. A running TIMER shows in the
battery's place, three seconds of battery, five seconds of timer.

The Bluetooth sign appears there while a Bluetooth link is up, and a yellow `F` marks the F key as
switched on.

## The bottom line

The bottom line is where the radio talks to you. It shows the RX and TX timers (`TX 0:42`, `RX 0:05`),
DTMF digits heard above the key help, Morse read live during receive (`CW CQ CQ`), and the reason when
PTT is refused (`NO TX: NOT HAM BAND`, `RX ONLY CHANNEL`, `TX TIME OUT` and so on).

While you transmit, a level bar for the microphone sits to the right of the TX timer. It follows MIC GAIN.
MIC METER in the TRANSMIT section turns it off.

A side with nothing on it shows how long ago it was last heard: `42S` in green, then minutes and hours.
The radio keeps the last 48 channels and frequencies heard until it is switched off, and the HEARD app
lists them.

## Broadcast FM in the VFO

Tune a VFO into 87.5 to 108 MHz and the radio plays the station through its own FM receiver, with no app
to open. The side shows `WFM`, the FM level and the RDS station name once it is heard. Tune out of the
range and the receiver is back on the radio chip. Transmit is refused there.

![Broadcast FM playing on A](img/main_wfm.png)

## The menu screens

MENU opens the list of sections. Each section and submenu starts at `01`. The corner shows the selected
position and the length of the current list. Type the number displayed beside an item to select it.

![The menu's sections](img/menu.png)

![Channel settings](img/menu_channel.png)

The pictures on this page use the firmware's own drawing code. The menu pictures are from the emulator.
