# Open UV-5R Mini · SQ3A Edition

## Unreleased

## v2.1.5 · December 17, 2026

### Radio menu, Multiwatch and programmer

- APRS diagnostics keep sampling while RX diagnostics are running. The timeline shows the modem mode and the report records why a read failed.

- **System → DTMF RX** is off by default on a fresh install. Updates retain the saved setting.

- In **Large Names**, VFO-B stays steady while Multiwatch scans. The **MW** badge shows its status and **MULTIWATCH ACTIVE** disappears after about two seconds.

- Submenus show just the category name. A shorter value footer leaves room for one more row.

- The main menu shows nine rows and the firmware version. Tap the flashlight key in the menu to access search and menu preferences.

- **Search Menu** finds settings and categories by name. Polish labels also match text typed without accents.

- **Multiwatch** has its own category after **Scan**. It can resume after a timed manual pause, and the VFO-B preview follows memory order.

- The menu save icon keeps the selected value and footer text in place.

- **Dual VFO Layout** is the first setting in **Appearance**, on the radio and in the web programmer.

- Removed the caption below the radios on the home page. Click the screen preview to enlarge it.

- Diagnostics places the RX and APRS controls above the communication log and opens separate panels as readings arrive.

- **Send changes to the radio** in Add-ons uses the full-screen progress view through the post-restart check.

- Add-on actions sit at the bottom right of every card and on the right of each row in the desktop list.

- The cable programmer checks the radio on all tabs. It reconnects automatically to the same radio and asks before using a different or unidentified radio.

- The theme icon in the header cycles through light, dark OLED and follow system.

- **Backup and restore** stores the codeplug, SQ3A preferences, startup picture, fonts and matched add-on binaries in one `.uv5r-backup` file. The target radio can be backed up before restoring. Legacy JSON codeplugs and CSV lists remain supported.

- **Tools** has sortable repeater columns and follows the radio menu under **Settings**. The connected firmware determines which settings can be edited. **Radio** houses the startup picture and fonts, **VFO** previews RX and TX frequencies, and **Files** organizes JSON backups, CSV channel lists and working copies.

- **FM Radio 2.3** mutes the speaker during seeking and checks frequencies faster. The arrows seek in both directions by default. **MENU** switches them to 100 kHz tuning or opens RDS. A VFO call takes over the screen and audio, then FM Radio resumes playback or continues seeking after the call.

- **View changes** on the update notice expands the offered release notes. The same button under **Updates** opens the notes for the selected firmware version.

- The bottom line confirms activation with **MULTIWATCH**.

- The centered **Installation by cable** card shows the risks before users open the installer.
- The installer ends at the installation step. Manage the startup picture under **Tools → Radio**.

- The radio menu starts with **Apps**, followed by **Channels**, **Scan**, **Transmit**, **Receive**, **Appearance**, **Bluetooth**, **System**, and **About**. Related settings appear together, including all three S-meter settings under **Appearance**.

- **Install update** in the connection notice starts the full-screen update flow immediately. Writing still requires MENU confirmation on the radio. Releases that require a cable open the cable installer.

- The home page shows **Install web app** when the browser offers PWA installation.

- **Battery Alert** offers LED, LED with sound, and sound only. The default LED mode gives three fast red flashes every 10 seconds. Sound modes play a tone once a minute.

- A short press of **V/M** confirms Frequency, Memory or Zone mode at the bottom of the display. The VFO header displays the zone name without an added `Z` prefix.

## v2.1.4 · December 16, 2026

### Single VFO and VFO Focus

- **Channel Tags → Off** hides the strip in Single VFO and VFO Focus. The name or large frequency moves down four pixels. The selected view controls RX/TX history and the graph.

## v2.1.3 · December 16, 2026

### Startup preferences and Signal Meter

- A new installation defaults to 30-second backlight and menu timeouts, per-section numbering, S-only readings with 500 ms averaging, Single VFO history and graph, a hidden icon strip in the two-panel view, and a 5-second standby LED pulse with a low-battery LED alert.
- **Signal Meter 2.1.** The graph below the S-scale starts with the first reading and displays very weak signals.

### Programmer and installer

- Updates, Add-ons, and Tools share one radio session in the programmer. **Show all versions** expands the list with one click.
- **Installer** shows the requirements and opens the cable installer in a new tab when the user clicks the launch button.
- **Home** scrolls with the workspace. **Channels** keeps all tabs visible above the list, with action buttons on the right and help under **More**. **Radio** groups settings in two columns on wider screens.
- Automatic read preferences are in the **Connect** menu. **Files** can download a JSON backup from the radio with channels, zones, VFOs, basic settings and DTMF/ANI.
- Add-on updates started from **Updates** show full-screen progress.

## v2.1.2 · December 16, 2026

### Wake the display with a key

- A function key pressed after the screen times out only wakes the display. Holding that key cannot trigger shortcuts or repeats. PTT still works on the first press.

## v2.1.1 · December 16, 2026

### Signal history and FM radio fixes

- The desktop **Installer** menu opens the cable installer in a new tab. Phones and existing installer section links show the launch button immediately.

- Cable installer confirmation checkboxes sit next to their labels. The entire row responds to taps and clicks.

- The cable installer distinguishes a failed COM port open from an interrupted transfer. The error log can be downloaded even before any firmware was sent.

- **Signal Meter 2.0** ships in the default build and is available in the add-on catalogue. It shows centered dBm and S readouts and a rolling 60-second graph. Press ***** or **#** to adjust averaging.
- **FM Radio 2.2** seeks with **=** or **MENU** and opens the RDS screen with **A/B** or **V/M**. Old diagnostics clear on successful start so incoming station information is visible.

## S.1.51 · 16 December 2026

- The installer lists the radio’s default shortcuts. Holding **4** opens the built-in signal meter when the optional meter is unavailable. **F → 4** opens the installed FREQ COPY app.
- **Weather channels** and **Last heard** now install as add-ons in external flash by default. Existing copies can be moved through Add-ons after upgrading. Their shortcuts retain the same assignments.
- Both VFO panels now have the same height and align the channel name, signal scale and TOT bar in the dual-VFO layouts.
- Opening Signal Meter during reception keeps the heard channel in Dual Watch and Multiwatch. The dBm reading, S-units and graph update during the transmission.

## S.1.50 · 16 December 2026

- The **Receive** menu groups squelch, RX tone, volume, audio leveling and AM FIX. The **Custom** profile exposes mute settings for CTCSS loss, FM noise and a signal drop. The browser programmer shows the live receive timeline in **RX diagnostics**.

- A short press of the star key is configurable in Button Map. It defaults to **Next Zone**. Holding the key locks the keypad.

- Assign **Next Zone** to a gesture in Button Map to switch zones, including during an active scan.

- V/M cycles through frequency mode, all channels and zone mode. Tap `*` to switch zones. The idle display alternates between the zone name and frequency.

- Key shortcuts such as Reverse, VFO selection, squelch and flashlight mode show brief confirmations on the bottom bar in the radio’s display language. Flashlight mode, squelch and tuning step immediately show the latest value. Other confirmations appear in order. The transmit timeout and system messages pause confirmation display timers.

- The programmer's buttons and the **Back up first** checkbox share the same right edge.

- **Add repeater** in the Channels tab opens the directory and returns to the list with the newly added channels selected.

- The channel editor automatically applies changes to the working copy. You can copy a channel as CSV, duplicate it or delete it.

- Dual Watch shows receive time once in the top bar in both the Classic and Large Names layouts.

- The transmit microphone meter fills more of the S-meter area with a clear gap above the channel name.

- The radio mutes FM squelch tails sooner, including on channels that use CTCSS only for transmit.

- **Repeaters** is now installed by default as an external add-on. Moving an older built-in copy frees 32 KiB of main flash. The installer reports the 76 KiB built-in app limit for the current layout.

- **Large Names** supports the VFO icon strip style, S-meter visibility and style, and the dBm reading. The active VFO can use a navy or daylight-blue background, or dim the other side.

## S.1.49 · 16 December 2026

- The home page carousel shows 41 radio screens in eight categories with short captions. The firmware overview gives practical examples.

- The thick S-meter fills green through S9 and uses the same color as the thin scale above S9.

- **Visit statistics** lets visitors opt in to UV‑5R Mini page view measurement in SQ3A Statistics and withdraw their choice.

- **VFO Highlight → Background** makes the active VFO easier to spot on a black display with a stronger navy tint.

- The **Bluetooth** menu shows the active BLE connection and up to eight bonds seen by the radio. Existing bonds appear when the devices reconnect.

- The **Installer** tab scrolls with the workspace, with the status strip above the form. A grouped checklist selects which apps to build in.

## S.1.48 · 16 December 2026

- The speaker mutes sooner when a received CTCSS tone drops while the repeater still holds its carrier.
- Large Names honors the VFO Background and Dim options. Signal readouts display **dBm** with its standard capitalization.

## S.1.47 · 16 December 2026

- **Transmit** groups microphone gain and compression. **System** groups DTMF decoding and how long received digits stay on screen.

- **Appearance → S-meter style** selects a thin or thick scale in any VFO layout. Automatic uses the layout’s usual scale.

- The home page shows twelve radio screenshots across six carousel categories, with manual navigation, a pause control and image previews.
- The cable installer explains why **Install** is disabled, including missing files, hardware selection and acknowledgements. The embedded view links to the standalone installer when serial access is blocked.
- A full-screen view covers firmware preparation, progress and verification after the radio restarts.
- The UV-5R Mini logo covers the home page, installer and programmer while the selected language loads.
- **Baofeng UV5R 0.2.17** opens the shared programmer, includes an offline catalogue and uses an Android service to maintain the radio session.

## S.1.46 · 16 December 2026

- The home page magnifier shows a radio screenshot with Multiwatch active.

- **Updates** can install newer versions of installed add-ons directly. After a successful firmware update and reconnection, the programmer offers to install any remaining compatible add-on updates.

- The programmer aligns the channel list and the editor on desktop. Scrolling and arrow-key navigation keep the current row in view.
- The larger menu font uses dedicated pixel glyphs, including Polish letters. Six items fit on screen, and long highlighted names scroll.

- **Appearance → Dual VFO Layout → Large Names** adds large channel names and full S-meter scales up to +60 dB with gradually filled segments.
- **Mic Compressor** reduces transmitted FM voice peaks, and **RX Leveling** attenuates louder received speech. Both options are off by default.
- Switching programmer tabs, including **Home**, keeps the radio connected during reads, writes, and updates. Progress stays visible above the current view.

- **Diagnostics** shows live APRS samples and a radio communication log, including programming traffic. APRS capture starts when the tab is open and the radio connects. JSON export is optional.

- **Baofeng UV5R 0.2.16** includes the updated programmer, with live diagnostics, improved channel scrolling and add-on updates.

## S.1.45 · 16 December 2026

- **Appearance → VFO Highlight → Background** tints the selected panel and keeps both VFOs at full brightness.
- The add-on catalogue checks the connected radio when opened and offers a manual refresh, a list view, and more previews and Polish translations. The catalogue calls SKINS **Themes**.
- In the channel name view, the VFO header shows the frequency while a zone is selected. Repeater transmission shows the TX frequency, then restores RX when PTT is released.
- Pausing Multiwatch shows a red status with an **EXIT** hint on the right. Writing channels or zones through the programmer immediately refreshes the scan list.
- The installer makes **Advanced settings** easier to find and keeps the section collapsed by default.
- The write confirmation now translates the entire summary of radio changes into Polish.
- On desktop, the channel editor uses the full workspace with a persistent details panel on the right. A floating bar on desktop and mobile shows the selection count and opens bulk editing.
- The installer lists published releases and their verified build times. Firmware and add-on transfers lock navigation until the operation ends.
- Mini Siege has a Polish description and an in-game screenshot.
- The default firmware build includes Repeaters, Battery, Signal Meter, Bluetooth Information and Bluetooth Programming.
- The installer previews the VFO layout after startup. On first installation you can choose the VFO mode, S-meter display and icon strip style. The welcome screen has separate settings.
- The home page has a new radio cutout with an overlapping LCD close-up. The sharing image shows key features and two firmware screen previews.
- **Baofeng UV5R 0.2.15** includes the updated programmer, add-on list view and installed-state refresh.

## S.1.44 · 16 December 2026

- Hold **1** at power-on for Single VFO, **2** for two VFOs, **3** for Dual Watch or **4** for Multiwatch VFO-B. The radio remembers the selection.
- **Appearance** appears above **System** in the menu categories. The Single VFO view vertically centres the channel name.
- The **About** pages show the support QR code first and the firmware website QR code second, with captions below both.
- The main VFO frequency shows three large decimal digits and two smaller raised digits. A trailing `00` is hidden.
- The home page adds a close-up from the radio photograph, VFO, battery and repeater screen previews, and a new sharing image. The catalogue omits Nearby repeaters.
- **Baofeng UV5R 0.2.14** updates the built-in programmer.

## S.1.43 · 16 December 2026

- The installer offers the radio menu language and previews three startup modes. The choices apply when a radio starts without saved SQ3A preferences.
- **Display → Boot screen** offers the project logo and direct VFO startup alongside the text and custom picture modes.
- The [uv5r.sq3a.pl installer](https://uv5r.sq3a.pl/) is now the primary site. GitHub Pages links keep the language and active tab.
- **Baofeng UV5R 0.2.13** uses the new domain for downloads and program links.

- **Display → Menu Text** offers larger labels. Long highlighted labels scroll.
- When VFO tags are off, **R** above the signal meter indicates Reverse.
- Pressing **A/B** during Multiwatch reception on B returns to VFO-A for the configured Multiwatch resume delay.
- The firmware installation screen displays Polish characters when the radio is set to Polish.

- The mobile programmer pins the firmware update button to the bottom of the screen and shows compiler downloads, build and radio transfer in a floating progress card.

## S.1.42 · 16 December 2026

### Menus, display settings and TOT sound

- **MENU** opens the section list. Items have global numbers by default, including inside sections. **A/B** opens the full list and **System → Menu numbering** can enable numbering by section.
- **Display** groups backlight, VFO layout, meter, language and startup settings. Battery calibration stays in **System**.
- With channel tags off, the channel name and frequency sit lower in each panel of the two-VFO layout.
- **System → TOT Sound** controls the local tone after a transmit timeout. It defaults to **On**.
- The web programmer and **Baofeng UV5R 0.2.12** show the updated labels and the TOT sound switch.

## S.1.41 · 16 December 2026

### Repeaters, VFO Focus, Multiwatch and add-ons

- **Baofeng UV5R 0.2.11 for Android** includes the revised add-on catalogue, confirmation prompts and visible install and delete progress.

- **Repeaters** shows seven entries and a single row of shortcut icons. **MENU** groups search, scanning, listening, settings and assignment to a VFO or memory.

- The **Add-ons** catalogue checks radio compatibility before importing data. Installing or deleting add-ons opens instructions for confirming on the radio, and transfer progress stays visible while scrolling. The import notice closes automatically after a successful read. **Repeaters** has an enlargeable screenshot in both languages.

- **Repeaters** can scan the whole catalogue or selected districts, resume after a configurable delay and revisit recently heard repeaters more often. After the carrier drops, use PTT to reply, or open the menu to assign the repeater to a VFO or save it to memory.

- The magnifier marks ordinary scanning. The **MW** badge changes colour for scanning, receiving, transmitting, waiting to resume, and pause.
- The transmit timeout countdown starts with transmission and shrinks the transmitting VFO's underline. The red LED flashes four times per second over the last 10 seconds.
- Tap **# (F)** and hold **A/B** to enlarge one VFO while Dual Watch or Multiwatch keeps running.
- **System → Menu numbering** remembers the choice between one globally numbered list (default) and numbering by section. **A/B** switches the view for the current session.
- The project and support QR codes are on separate **About** pages reached with the arrow keys.

- **System → Channel Tags → Off** gives the channel name or frequency and the S-meter track more height in the two-VFO layout. **H/L** identifies transmit power beside the name.
- A disk icon in the lower right confirms a write to memory. Shortcut feedback stays visible and a channel write shows its channel number.

- The programmer rechecks the release list when opening Updates or returning to the tab, including when the browser already has a cached copy.

## S.1.40 · 15 December 2026

### Single VFO, Multiwatch, add-ons and programmer

- **Single VFO** offers Classic, RX/TX History and History + Graph. The history layouts fit up to 12 characters in a single tall row and show the last completed RX and TX. The signal view's **=** key opens the duration and peak readings.

- The channel editor offers an RX volume correction from −7 to +7 steps. The radio applies it to the memory being heard in Dual Watch and Multiwatch too.

- Button Map and the on-radio shortcut editor use the radio language for recognised app names and actions.

- Polish now covers cable and Bluetooth programming, more menu and pairing messages, the empty battery screen, core and in-app updates, FM radio, system information, Task Manager and more APRS messages.

- **Bluetooth → BLE Compatibility** keeps the radio's name and address discoverable for bonded Windows computers after the pairing window closes. The control link still requires encryption.

- On phones, the edit and move controls fit in two columns. Wide channel tables scroll horizontally inside the list.

- The top bar shows **MW** and elapsed time in **MM:SS**. The Multiwatch timer is green during receive and red during transmit on either VFO. Pausing Multiwatch dims the badge.

- The radio wakes its display for programmer reads and writes, image and font transfers, and system or add-on updates. Transfer progress is visible on the radio.

- The web programmer shows a floating download card with the current step, progress percentage and final result when importing radio data after connecting.

- **System → Channel Tags** adds a **Subtle** style with colored text on faint backgrounds below the channel name or frequency.

- During reception on A, the Multiwatch scan row on B keeps the last displayed channel number and name. Before the first probe it shows **SCAN PAUSED**.

- Opening **Signal Level** during Multiwatch reception on B holds the channel being heard. Closing the meter restores Multiwatch with the previous A/B selection.

- The radio pauses reception and mutes the speaker during firmware, add-on, startup image and font uploads. Reception resumes after completion, cancellation or a transfer timeout.

- Key help moves one page at a time. From main-screen help, press a number from 1 to 7 to edit that shortcut or press **MENU** to open Button Map.

- The built-in Signal Level view shows dBm in 0.5 dB steps. A 12 or 6 dB zoom ruler below the full S-meter shows changes from a held reference.

- On first start, holding **V/M** opens the built-in signal reading, **A/B** opens the watch mode picker and **MENU** opens Quick Menu. Double-press **=** for the scan list. Quick Menu also includes backlight, S-meter settings and battery.

- Each menu section and Button Map have their own numbering. Digits open a section from the main menu or select an item in the current list.
- **About** adds a third page with QR codes for the project website and the Buy Me a Coffee link. Each code can be displayed on its own.
- The **Repeaters** add-on browses the Polish 2 m and 70 cm FM catalogue on the radio. Search by callsign or district, listen to the highlighted entry, and assign it to VFO A, VFO B or a free memory.

- Android, bug reporting and the changelog are available as separate pages from the menu. The changelog gives each release its own card and loads five at a time.
- **Before installation** in the installer explains where to select the radio variant and firmware version.
- **About the project** covers Open UV-5R Mini features, SQ3A Edition additions, and the status of APRS and TNC KISS, with links to the Polish and English guides.
- The **Android** page shows app release notes on expandable cards, five versions at a time.
- Cards and notices use consistent borders across the website and wiki.
- The add-on catalogue starts with amateur radio tools, followed by other tools and games. Add-ons requiring hardware changes appear in a collapsed section at the end.

- The **Battery** add-on shows voltage, calibration, charge history, time spent transmitting, receiving and on standby, and a remaining-time estimate.

- **MW Fast** skips quiet VFO-B channels sooner. Channels with a possible signal keep the full carrier and tone check.

- **Baofeng UV5R 0.2.10** includes the new mobile channel editor, RX volume correction and add-ons grouped by purpose.

## S.1.39 · 15 December 2026

### Backlight, Multiwatch, Bluetooth and the Android programmer

- **System → Backlight** adds timeouts of 30 seconds, 1, 2 and 3 minutes. Saved shorter timeouts retain their values.
- The flashlight key cycles through steady light, short flashes at intervals of 5 s, 3 s or 1 s, then off.
- **BT Pairing** asks before disconnecting an active device and starts discovery after that link closes. The pairing screen and Chrome programmer wait for the active PIN exchange on Windows.
- Multiwatch applies the return target after the automatic resume delay. PTT-B uses the channel shown on B. The separate **PTT-B Reply** switch was removed.
- The S-meter adds a tick at **S9+10 dB** on both VFOs and in every scale layout.
- Button Map can open the VFO watch mode picker or cycle to the next mode, for example when holding **A/B**.
- The text startup screen places **SQ3A.PL** above the radio name and battery status. The firmware version and build time appear at the bottom.
- The programmer reconnects to the same radio after a firmware or add-on update, including when Bluetooth drops before the final reply. It checks the update after reconnecting.
- Baofeng UV5R 0.2.9 shows explicit **Pair** and **Cancel** actions, refreshes the LCD independently of the keypad, and runs the web programmer over the native connection. The app checks for app updates at startup and for firmware updates after connecting.
- The **Connect** button on the home page and in the installer opens the cable or Bluetooth choice in the programmer.
- The radio redraws only the changed part of the progress bar while receiving the system or an add-on. After restart, one bar covers verification and copying, reaching 100% after the final check. The post-restart display change takes effect after a full cable update.
- When the S-meter is enabled, both VFOs keep their scale visible. The scale is dimmed where there is no current reading.
- The Bluetooth pairing screen keeps a steady image and gives PIN entry its own timeout. An abandoned or expired attempt releases its unfinished connection. **MENU** retries and **EXIT** returns to the Bluetooth settings.

## S.1.38 · 15 December 2026

### Timed Multiwatch skips and GitHub bug reports

- When Multiwatch stops on a B signal, **UP** skips its frequency for three minutes and **DOWN** skips it until restart. **MW Skip Time** accepts 1–30 minutes. The frequency returns after the timer expires, even if the B scan temporarily had no eligible channels.
- **Report a bug** prefills a public GitHub issue. Follow its replies, status and fix in GitHub Issues.
- Baofeng UV5R 0.2.8 for Android includes the Polish label for the new Multiwatch setting.

## S.1.37 · 15 December 2026

### Quick Menu, Bluetooth and the Android app

- The home page can prepare or copy a bug report to send by email.

- Baofeng UV5R for Android has a pixel-art radio icon in the app’s mint and dark-green palette.

- Reception and transmission share a shorter antenna icon, coloured green and red respectively. In standby, the active VFO shows a muted S-meter scale.

- The home page gives Baofeng UV5R for Android its own section with an APK download and a setup guide.

- **Manual battery calibration.** Enter the current charge percentage on the radio keypad to calibrate the display at partial charge.

- **Multiwatch return channel.** Choose whether B shows the last heard channel or the channel assigned to VFO-B when you return to A or manually resume Multiwatch.

- **Quick Menu.** Hold **MENU** and press `1`–`9` or `0` to open one of ten shortcuts to radio settings or installed apps. Shortcuts can be reassigned on the radio.

- Release labels omit a zero minor component, so the tag `v1.0.36` is shown as **S.1.36**. The installer still recognises earlier labels.

- The backlight pulses before sleep and during standby keep the display black, including with **Daylight Display** enabled.

- **Bluetooth LE.** The **Bluetooth → BT Pairing** screen shows the radio name, PIN and countdown. A phone and a computer can be paired in turn. One remote control session is active at a time.
- The radio advertises its service UUID in the primary BLE advertisement and retries key distribution if the controller queue is busy. Baofeng UV5R 0.2.7 and the web programmer make device selection and connection errors clearer.

## S.1.36 · 15 December 2026

### Reception, microphone meter and updates

- Multiwatch messages show which VFO has reception or a carrier. The green Y-shaped antenna indicates active reception.
- During transmission, the microphone level takes the S-meter’s place on the transmitting A or B panel. The bottom row is available for messages and the transmit timer.
- Dual Watch listens for a reply after transmitting on the other side during a manual A/B delay. Busy lock respects the VFO already being heard. Release both PTT buttons after overlapping presses before starting another transmission.
- After PTT-B, Multiwatch listens for the reply on the same channel’s receive frequency. Scanning resumes after the quiet interval set in **MW Resume**.
- The LCD controller sleeps when the backlight times out and stops refreshing the panel. The picture returns about 120 ms after a key press or incoming signal. Standby backlight flashes leave the screen black.
- **Updates** handles firmware updates and lists newer add-on versions. Install, update and remove modules in **Add-ons**.
- SQ3A versions use short labels such as **S.1.35**. Version lists show the latest five releases and can expand to show older ones.
- The text startup screen shows the SQ3A version, UTC build date and time, and **SQ3A.PL**.
- The firmware update card shows the current stage and measurable progress. Search and filters now sit above the app catalogue.
- The home page describes SQ3A Edition’s firmware features and explains how to report bugs.

## S.1.35 · 15 December 2026

### Daylight display and link previews

- **Daylight Display** uses a white background on the main screen and menus. Toggle it in **System** or assign it to a shortcut. Switching it off restores the selected skin.
- The home page, installer and programmer have link preview images and descriptions. **Buy me a coffee** sits at the bottom of the sidebar and pulses gently when the system allows animations.

- The radio menu and web programmer explain the 1:1, 1:2 and 1:4 listen windows and how sleep differs from battery saving.
- Standby backlight flashes keep the LCD blank. A key press or reception brings the screen back.
- The Multiwatch B tags follow the channel named on the large line. The scan preview updates only the small label above it.
- A green Y-shaped antenna indicates reception on the main screen.
- The app catalogue includes expandable radio screenshots for Radio skins and Task manager. The site and user guide default to the light theme.
- The web programmer can ask or automatically read channels, zones, settings, DTMF and VFOs after connecting. Local edits are preserved.
- The main screen shows the transmit frequency while transmitting through a repeater and restores the receive frequency afterward.
- The **System** menu keeps related audio, display, power, key, language and startup settings together.
- The main-screen S-meter adds +30 and +50 dB ticks above S9. Only 20, 40 and 60 are labelled, including in the view with dBm.

## S.1.34 · 15 December 2026

### Clearer S-meter and adjustable refresh

- The main screen shows the S reading at the top and a horizontal scale below the channel label. With dBm enabled, the shorter scale leaves room for dBm below the S reading on the right.
- **S-Meter Rate** offers a live reading or an averaging window from 100 to 1000 ms in steps of 100 ms. The numbers and scale update together.
- Multiwatch omits every B scan entry that shares VFO A's receive frequency. Retuning A restores eligible entries from the saved list.
- The website sidebar has a green SQ3A.pl-style “Buy me a coffee” button in Polish and English.
- Radio screenshots can be enlarged from the app catalogue. Research notices and requirements sit below the description and span the card.

## S.1.33 · 15 December 2026

### Continuous Multiwatch reception on VFO B

- Multiwatch stays on the received B channel while squelch is open. It checks priority VFO A while scanning and after B falls quiet. PTT-A can still reply immediately on A.
- The Polish home page and guide show screenshots captured with the firmware set to Polish. Click a screenshot to enlarge it in place.

## S.1.32 · 15 December 2026

### Android, AM reception and channel editor

- Android 0.2.6 is named **Baofeng UV5R**. Fixed Polish labels on phones with an English system language. The app loads radio setting translations on demand and waits for Android to finish pairing before opening the radio control channel.
- Corrected the AM audio selector and brightened the default inactive VFO color. Removed a compiler warning from the update marker.
- The channel editor distinguishes squelch 0 from using the active VFO setting. Importing the CHIRP tuning step leaves squelch inherited.
- The installer explains when to try PTT-B to enter update mode and links to the NRFB V0.05 report for error 0x88.
- The **Radio** tab groups connected radio settings and adds search and bilingual explanations. Connection status is on the left side of the header.
- The zone editor uses the full width of the tab. Find and select zone channels in one view.
- Improved the layout of Channels, Radio settings, DTMF and VFO on narrower screens.

## S.1.31 · 14 December 2026

### Polish update messages

- The radio's update screen shows translated confirmation, progress, results and error messages in Polish. The **Apps** tab sends release notes in the language selected on the radio.
- The **Apps** tab and cable installer show update progress and messages in Polish. Older release notes are now available in Polish.
- Android 0.2.5 shows Polish explanations when the radio refuses a command. The screen preview follows the language selected on the radio.

## S.1.30 · 14 December 2026

### Website, installer and release history

- Sidebar links use the same browser tab. Switching between Remote control, Apps and Tools preserves the radio connection. The sidebar includes **Buy me a coffee**, labelled **Postaw kawę** in Polish.
- Installer controls and content fit the width of their panels. The website shows the full SQ3A release notes in Polish and English, five releases at a time.

### About and software

- The arrow keys switch between two **About** pages. The first shows the hardware variant, version and build. **Software** shows SQ3A contact details and Open-UV5R-Mini v1.0.25, the project and release the fork started from.

### Switching Multiwatch and transmitting on B

- Selecting A starts Multiwatch. Selecting B hides its icon and starts ordinary Dual Watch. **EXIT** pauses or resumes Multiwatch on A. The pause survives switching to B and back.
- Before the first reception, PTT-B can transmit on the memory assigned to B even when it is outside the scan list. Changing power on B no longer crosses out TX on a correctly assigned repeater.
- **DOWN** temporarily skips a frequency in the scan. After manually selecting that memory on B and returning to A, you can transmit on it while the scanner continues to skip it.

### Standby pulse and low battery alert

- Under System you can pulse the green LED, the backlight or both, or turn the pulse off. Set the interval from 1 to 60 seconds.
- The separate **Battery alert** flashes the red LED twice at low charge while on standby. The LED stays steady during transmission and the alert pauses when charging is detected.

### Radio skins

- **SQ3A Skins 1.1** contains five ready-made radio palettes, a preview and an editor for ten colours. The radio stores up to six named custom skins and keeps them after a restart.
- The SQ3A Edition website offers light and Dark OLED palettes with an optional system setting. Android uses its system light or dark mode.

### Radio menu

- Menu v2 opens a separate edit screen showing the setting, current value and an explanation in Polish or English. **SYSTEM → MENU VERSION** restores the classic list editor. The radio remembers the choice.
- **SCAN ADD** in Menu v2 shows the channel's ordinary scan membership. Change it with the arrow keys and save with **MENU**.

### SQ3A Edition website

- A shared sidebar links the installer, remote control, apps, tools and release history. Open it at the top left on a phone. UV-5R Mini and SQ3A Edition identify the site on the left. The radio connection is on the right. Dark OLED uses a black background and navy panels.
- In the channel table, choose ±0.6 MHz, ±7.6 MHz, zero or a custom offset. The RX and TX columns show full frequencies. Use the handle to drag a channel or a selected group.
- When the site detects an older SQ3A release, it offers to show the update. You can postpone it. The release list and notes are available without connecting a radio.
- SQ3A confirmed the **5RMINI NRFB with factory V0.05 and hardware V1.7** on one unit. Choose the file for your factory variant.

### Scan display

- During ordinary memory scanning the display advances to the next listed channel roughly once per second. The small Multiwatch B row updates at the same rate. The scanner no longer waits an extra 220 ms for the ordinary preview. When scanning stops on a signal, the channel appears immediately.

### Signal meter

- The dBm and S readings on the main screen and in the S-meter app stay steady through rapid 1 dB swings. A 1 dB change appears after 250 ms of stable readings. A change of 2 dB or more appears on the next reading.

### Build identification

- **ABOUT** displays the **SQ3A-** prefix, the build time in UTC to the second and the hardware variant. A release uses its version number and a development build uses a short Git identifier.
- The installer distinguishes SQ3A releases from upstream ones and shows the build time after compilation. **Apps** can also read that time from a connected radio running the new firmware.

### Offsets and scanning

- **Repeater offset.** Changing a channel or side no longer copies the offset from the previous memory. Changing a simplex RX frequency moves TX with it. If a memory already has the wrong TX frequency, correct it once after checking RX and TX.
- **Channel editor.** Changing RX in the table or saving with Enter in the editor preserves the sign and offset. Opening the TX field on a receive-only channel leaves TX disabled.
- **Multiwatch-only channels.** Turn **SCAN ADD** off. Tap **# (F) → MENU → \***, select the channel number with **MENU** and save with **#**. The channel stays outside ordinary scanning. Selecting its zone alone leaves it out.
- **Empty zone.** Ordinary scanning displays **NO CHANNELS** if the zone has no eligible channels. Temporary skips in the two scanners are independent.
- **Multiwatch resume.** After checking A, the radio no longer adds another minimum listening interval to the configured wait when B has no carrier.

## S.1.29 · 14 December 2026

### Repeater offsets in memory mode

- **Persistent save.** Confirming the offset or direction with **MENU** saves the transmit frequency in the selected channel. Previously the old value returned after changing channels or restarting, including after an update. **EXIT** cancels an edit. Remote settings save changes immediately.
- **Other settings.** Saving preserves the channel name, tones, scan settings and other fields. Receive-only channels remain receive-only.
- **SR3PO.** If the memory still has the wrong offset, set **TX/RX OFFSET** to `7600` kHz and **SHIFT DIRECTION** to **−** once after updating. Confirm both with **MENU**. At RX 439.200 MHz this gives TX 431.600 MHz.

Changing channels, restarting and reading the same memory in two firmware versions were tested in the emulator. Updating a physical radio remains to be tested.

## S.1.28 · 14 December 2026

### Multiwatch VFO B

- **PTT-B before the first reception.** With **PTT-B REPLY** enabled you can use the memory assigned to B straight away, including after a restart or during a pause. Previously TX stayed crossed out beside names such as SR3XX until the first reception.
- **Channel selection.** The channel must be on the list, have scanning enabled and have a stored transmit frequency. After reception, **LAST RX** takes priority. Scrolling the scan list does not select a reply channel.
- **Messages.** The radio distinguishes a receive-only channel, exclusion from the list and changed memory settings. On refusal it does not transmit on a different channel.

The SR3XX entry from the channel editor's repeater directory was tested in the emulator. A physical radio test remains to be done.

## S.1.27 · 14 December 2026

### Signal Meter app

- **dBm and S readings.** Four large characters, including the minus sign, fit in their own field. Changing the number leaves the beginning of S9+20 visible.
- **Redraws.** The meter replaces changed digits and sections of the bar and graph. The history advances even when its first and last points are at the same height.
- **Peak.** The light peak marker stays inside the bar and leaves no marks as it moves. Tap **# (F) → ↑** to set the peak to the current reading. The bottom row and shortcut hint follow the Polish radio language.

The firmware draws the meter. You can keep an installed **SIGNAL METER 1.3** module. A check on the physical display remains to be done.

## S.1.26 · 14 December 2026

Changes in SQ3A Edition for the Baofeng UV-5R Mini since the Open UV-5R Mini base `v1.0.25`.

### Signal strength display

- **Smooth dBm and S-meter updates.** The radio replaces changed characters and bars. The line remains visible and the dBm unit stays in place, including between −100 and −99 dBm.
- **Multiwatch VFO B.** During a brief priority check of A, the latest reading from B stays visible. On returning to B the receiver updates it. If A takes over, B's reading disappears.

### Website and channel editor

- **Polish wiki.** The radio manual, channel editor chapters, app catalogue, module development guide and API table descriptions were translated. Search accepts Polish letters with or without accents. The English manual and release archive are available from the wiki navigation.
- **SQ3A Edition website.** Direct links open the installer, apps, channel editor and repeaters. The fork section introduces Artur Kosonowski (SQ3A) and links to SQ3A.pl, the fork source and the upstream project. The app catalogue supports category filtering.
- **Moving channels.** Select one channel or a group, move the selection by one slot, or insert a group at a specified number. Records keep their settings and zone membership. The move can be undone.
- **FM repeaters.** The editor searches 2 m and 70 cm entries from Przemienniki.eu by call sign, town, locator or frequency. Selected entries go into free slots in the working channel list.

### Scanning and monitoring

- **Signal strength readout.** In **SYSTEM → S-METER** choose S on the right, dBm on the left, both, or bars only. Crossed-out **TX** appears to the right of the channel name.
- **Multiwatch VFO B**, formerly Active Scan. A has priority and B checks channels marked **SCAN ADD** in its zone. The screen shows the Multiwatch state and the last B channel. PTT-B can reply to the last received channel by default. When you select B manually it transmits using B's settings. **MW RESUME** sets the delay before scanning resumes. The default is five seconds.
- **Initial Multiwatch channel.** Before first reception, the B panel shows the assigned channel or VFO frequency. The assigned channel gets the first scan window if it is on the list. Turning scanning off for that channel also removes it as the active PTT-B reply target.
- **Multiwatch zones and channels.** The scan list can combine multiple zones and individual channels. Zones appear first. The radio remembers a custom list and visits a shared channel once per ordinary cycle.
- **PTT-A and pausing.** Transmitting interrupts the B scan. After PTT-A, the radio stays on A and waits for silence before counting down. **EXIT** pauses and resumes scanning. **F → EXIT** restores the ordinary A/B display and **F → 8** shows A only.
- **Receiving and transmitting on A.** A longer listening window catches a carrier when returning to A. Waiting for tones on B does not defer checking A for more than a second. PTT-A also works after releasing PTT-B during its transmit tail.
- **A priority and smart Multiwatch.** Set how often to check A from one to five B channels. Smart mode checks recently active channels more often. Up advances a stopped scan and Down skips the frequency until power-off.
- **Key sound.** A quiet click is the default. Under System you can still choose the standard tone or turn the sound off.
- **Scan list shortcut.** From the main screen tap **# (F)** and then **MENU** to open **SCAN LIST**. **MENU** starts scanning from the list. Hold **#** on the main screen to start or stop ordinary scanning, or pause and resume Active Scan. Both actions can be assigned in **BUTTON MAP**.
- **Dual Watch countdown after A/B.** The top bar shows seconds until monitoring resumes. In **SCAN → DW RESUME** choose one to fifteen seconds. The default is five seconds of inactivity. A key, transmission or signal on the selected side restarts the delay.
- **Visible ordinary scan channels.** Hold **#** in memory mode to see checked channel numbers and names in order. **SHOW SCAN CH** switches the on-screen scan preview.
- **Optional DTMF decoding on reception.** **SYSTEM → DTMF RX → OFF** turns off digit recognition and shortcuts triggered by received codes. Tones can still be heard in a conversation. DTMF transmit functions continue to work.

### Polish interface

- **Radio app menus and help.** Polish names and key instructions were added for 50 extra modules, along with recognised fixed labels. The installer and protocol still use the app identifiers.
- **SQ3A Edition website.** Polish covers the project page, app catalogue, remote control, editor and app builder. Search accepts Polish and original app names. The website and installer share a language setting.
- **Radio.** Polish menus include **CHANNELS**, key help, the scan list and messages with Polish letters. Select Polish in **MENU → SYSTEM → LANGUAGE**. **LED INTERVAL** sets the green standby LED interval from one to sixty seconds.
- **Installers.** The browser installer has a language selector. Launch the computer installer with `python tools/uv5r_flasher.py --lang pl` for Polish. Builds with saving enabled remember the radio language, DTMF setting and Dual Watch delay.
- **Battery calibration.** In **SYSTEM → BATTERY CAL** set the current reading to 100% or restore the factory scale. Calibration affects the percentage display only.
- **Power-on screen.** A green, editable radio name appears against black, with smaller battery percentage and voltage below it. Choose **SYSTEM → BOOT SCREEN → PICTURE** for a saved or uploaded image.

### APRS and experimental YSF reception

- **SQ3A Radio 0.2.2 for Android.** Added Polish translations for radio settings and responses. The **# / F** key explains the scan list shortcut. Polish frequency fields accept a decimal comma.
- **SQ3A Radio 0.2.1 for Android.** Added PIN pairing guidance, more detailed Bluetooth messages, Polish by default, a language selector and clearer connection and radio controls.
- **KISS TNC groundwork.** The firmware exposes the last valid AX.25 frame to Android, and the app shows received APRS packets. Added a KISS codec, tests for both directions with a simulated TNC and tests for APRS-IS forwarding rules.
- **Android and APRS diagnostics.** Added the native SQ3A Radio project with BLE and USB, a screen preview, keypad and settings. Compatible firmware can save GPS coordinates and report counts for sync, data, valid AX.25 frames and FCS errors.
- **APRS SQ3A 1.6.** Added the default PL/EU 144.800 MHz profile, automatic regional selection and a manual setting. Change the frequency in the APRS app or **Tools → Radio → APRS Frequency** on the site. APRS modulation on the main screen receives on the selected side or channel.
- **APRS SQ3A 1.7.** Polish labels for stations, messages and settings follow the radio system language.
- **APRS reception.** The firmware accepts a valid frame even when the modem has used all opening flags for synchronisation. The emulator checks the station list, message reception and binary TNC reads. The SQ3A bundle's app catalogue opens the same version as the installer.
- **YSF / C4FM.** A computer prototype decodes FICH headers from demodulated WAV samples for file-based tests. Running the decoder on the radio remains in development.

### Verification

The automated checks and standard and debug builds for NRF and NRFB passed. Emulator coverage included scan list filtering, returning to a conversation after the Dual Watch delay, turning DTMF off, saving settings across a restart and both power-on screen modes.

Physical radio testing of these changes remains to be done.

[SQ3A guide](docs/SQ3A.md) · [SQ3A test plan](testing.md#sq3a-edition) · [Upstream Open UV-5R Mini](https://github.com/MegaTheLEGEND/Open-UV5R-Mini)
