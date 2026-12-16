// The keys are names sent by the monitor protocol. Do not use translated labels
// to choose a group or to identify the setting when writing to the radio.
export const radioGroups = [
  ['channel', 'Kanał i odbiór', 'Channel and reception', 'Częstotliwość, blokada szumów, modulacja i tony.', 'Frequency, squelch, modulation and tones.'],
  ['watch', 'Skanowanie i nasłuch', 'Scan and watch', 'Dual Watch, Multiwatch, zakres i wznawianie skanu.', 'Dual Watch, Multiwatch, scan range and resume.'],
  ['transmit', 'Nadawanie i VOX', 'Transmit and VOX', 'Moc, przesunięcie TX, mikrofon i ograniczenia.', 'Power, TX offset, microphone and limits.'],
  ['audio', 'Dźwięk i DTMF', 'Audio and DTMF', 'Głośnik, dźwięk klawiszy i dekodowanie DTMF.', 'Speaker, key sounds and DTMF decoding.'],
  ['display', 'Ekran i język', 'Display and language', 'Podświetlenie, wskazania sygnału i ekran startowy.', 'Backlight, signal readings and startup screen.'],
  ['power', 'Bateria i czuwanie', 'Battery and standby', 'Uśpienie, oszczędzanie energii i błyski diod.', 'Sleep, power saving and LED flashes.'],
  ['keys', 'Klawisze i skróty', 'Keys and shortcuts', 'Blokada klawiatury oraz akcje przypisane do klawiszy.', 'Keyboard lock and assigned key actions.'],
  ['connection', 'Łączność', 'Connectivity', 'Połączenia z telefonem i komputerem.', 'Connections to phones and computers.'],
  ['apps', 'Ustawienia aplikacji', 'App settings', 'Ustawienia dostępne dla zainstalowanych aplikacji.', 'Settings exposed by installed apps.'],
  ['other', 'Pozostałe ustawienia', 'Other settings', 'Opcje zależne od wersji oprogramowania radia.', 'Options that depend on the radio firmware.'],
];

const guide = {
  channel: {
    'A/B': ['Wybiera aktywną stronę A lub B. Ustawienia kanału poniżej dotyczą tej strony.', 'Selects side A or B. Channel settings below apply to the selected side.'],
    MEMORY: ['Wybiera strojenie częstotliwości VFO lub pracę na zapisanych kanałach MR.', 'Switches between free tuning (VFO) and saved memory channels (MR).'],
    FREQUENCY: ['Częstotliwość odbioru aktywnej strony, w MHz.', 'Receive frequency of the active side, in MHz.'],
    'CH NAME': ['Zmienia nazwę aktualnego kanału pamięci. Pole jest dostępne w trybie MR na zapisanym kanale.', 'Renames the current memory channel. Available in MR mode on a saved channel.'],
    SQUELCH: ['Wyższy próg wycisza słabe sygnały. Wartość 0 otwiera odbiór bez blokady szumów.', 'Higher levels mute weak signals. Zero leaves the squelch open.'],
    STEP: ['O tyle zmienia się częstotliwość po jednym kroku strojenia w VFO.', 'Frequency change for one tuning step in VFO mode.'],
    BANDWIDTH: ['Wybiera szerokie lub wąskie FM. Dostępne opcje zależą od pasma.', 'Selects wide or narrow FM. Available choices depend on the band.'],
    MODULATION: ['Określa sposób odbioru sygnału, np. FM lub AM. Tryb AUTO wybiera AM w paśmie lotniczym.', 'Selects how the signal is decoded, for example FM or AM. AUTO uses AM on the airband.'],
    'RX TONE': ['Otwiera głośnik po odebraniu wybranego tonu CTCSS lub kodu DCS.', 'Opens the speaker when the selected CTCSS tone or DCS code is received.'],
    'AM FIX': ['Koryguje wzmocnienie odbiornika w AM przy silnych sygnałach.', 'Adjusts AM receiver gain on strong signals to reduce overload.'],
  },
  watch: {
    'WATCH MODE': ['Wybiera odsłuch jednej strony, Dual Watch A/B lub Multiwatch. W Multiwatch strona A uruchamia skan listy B, a wybór B przywraca zwykły Dual Watch.', 'Selects single-side listening, Dual Watch A/B or Multiwatch. In Multiwatch, selecting A scans the B list and selecting B returns to Dual Watch.'],
    'DUAL WATCH': ['Sprawdza na przemian wybrane częstotliwości A i B.', 'Checks the selected A and B frequencies in turn.'],
    'DW RESUME': ['Czas do wznowienia Dual Watch po ręcznym przełączeniu A/B.', 'Delay before Dual Watch resumes after a manual A/B switch.'],
    'MW A PRIORITY': ['Określa, po ilu kanałach z listy B Multiwatch ponownie sprawdza VFO A.', 'Sets how many B channels Multiwatch checks before revisiting VFO A.'],
    'MW SMART': ['Częściej sprawdza częstotliwości, na których wykryto ostatnio aktywność.', 'Rechecks recently active frequencies more often.'],
    'MW FAST': ['Szybciej pomija ciche kanały B. Możliwe sygnały i tony CTCSS lub DCS sprawdza przez zwykły czas.', 'Skips quiet B channels sooner. Possible signals and CTCSS or DCS tones get the usual listening time.'],
    'MW RESUME': ['Czas ciszy przed wznowieniem skanowania. Po nadaniu radio czeka na odpowiedź na użytym kanale.', 'Quiet interval before scanning resumes. After transmitting, the radio waits for a reply on the channel used.'],
    'MW RETURN CH': ['Po wznowieniu skanu Multiwatch pokazuje ostatni odebrany kanał lub kanał przypisany do VFO-B. PTT-B używa kanału pokazanego na B. Podczas odbioru i odliczania jest to odebrany kanał.', 'When scanning resumes, Multiwatch shows the last heard channel or the memory assigned to VFO-B. PTT-B uses the channel shown on B. During reception and the countdown, it uses the received channel.'],
    'MW SKIP TIME': ['Gdy Multiwatch zatrzyma się na sygnale B, GÓRA pomija częstotliwość na wybraną liczbę minut. DÓŁ pomija ją do restartu.', 'When Multiwatch stops on a B signal, UP skips its frequency for the chosen number of minutes. DOWN skips it until restart.'],
    'PTT-B REPLY': ['W starszym firmware włącza lub blokuje użycie PTT-B podczas skanowania Multiwatch na A.', 'On older firmware, enables or blocks PTT-B while Multiwatch scans on A.'],
    'SHOW SCAN CH': ['Pokazuje na ekranie sprawdzane kanały podczas skanowania.', 'Shows the channels being checked during scanning.'],
    'SCAN MODE': ['Po wykryciu sygnału skan może ruszyć po czasie, po zaniku sygnału albo zakończyć się na kanale.', 'After detecting a signal, scanning can resume after a delay, resume when the signal ends, or stop on the channel.'],
    'SCAN ADD': ['Decyduje o udziale kanału w zwykłym skanowaniu. Kanał możesz dodać ręcznie do listy Multiwatch niezależnie od tej opcji.', 'Includes the channel in ordinary scans. You can manually add it to Multiwatch independently.'],
    'SCAN FROM': ['Dolna granica częstotliwości dla skanowania VFO, w MHz.', 'Lower frequency limit for VFO scanning, in MHz.'],
    'SCAN TO': ['Górna granica częstotliwości dla skanowania VFO, w MHz.', 'Upper frequency limit for VFO scanning, in MHz.'],
    'TSCAN SAVE': ['Wybiera, czy wykryty ton zastosować do odbioru, nadawania czy obu.', 'Applies a detected tone to receive, transmit or both.'],
  },
  transmit: {
    SHIFT: ['Określa, czy częstotliwość nadawania jest wyższa (+), niższa (−) lub taka sama jak częstotliwość odbioru.', 'Sets transmit above (+), below (−) or on the receive frequency.'],
    OFFSET: ['Różnica między częstotliwościami nadawania i odbioru. Na stronie wpisz ją w MHz, np. 7,600 albo 0,600.', 'Difference between transmit and receive frequencies. Enter it in MHz here, for example 7.600 or 0.600.'],
    'TX POWER': ['Ustawia moc nadawania. Opcja wyłączenia pozostawia kanał do odbioru.', 'Sets transmit power. Off makes the channel receive-only.'],
    'TX TONE': ['Wysyła wybrany ton CTCSS lub kod DCS podczas nadawania.', 'Sends the selected CTCSS tone or DCS code while transmitting.'],
    'TX TIMEOUT': ['Przerywa pojedyncze ciągłe nadawanie po ustawionym czasie.', 'Stops a continuous transmission after the configured time.'],
    'BUSY LOCK': ['Blokuje nadawanie na częstotliwości VFO, na której radio właśnie odbiera.', 'Blocks transmission on the VFO frequency the radio is currently receiving.'],
    ROGER: ['Wysyła sygnał dźwiękowy na zakończenie nadawania.', 'Sends a beep at the end of a transmission.'],
    'TAIL ELIM': ['Ogranicza krótki szum słyszany na końcu sygnału.', 'Reduces the brief noise at the end of a signal.'],
    'RPT TAIL': ['Ustawia czas wyciszenia głośnika po nadawaniu przez przemiennik.', 'Sets how long the speaker is muted after transmitting through a repeater.'],
    'PTT ID': ['Ustawia moment wysłania identyfikatora DTMF na początku lub końcu nadawania albo w obu momentach.', 'Selects when the DTMF ID is sent: at the start, the end or both.'],
    VOX: ['Uruchamia nadawanie głosem bez naciskania PTT.', 'Starts transmitting when you speak without pressing PTT.'],
    'VOX LEVEL': ['Poziom głosu potrzebny do uruchomienia nadawania przez VOX.', 'Sets the voice level that triggers VOX.'],
    'VOX DELAY': ['Określa, jak długo VOX kontynuuje nadawanie po ustaniu głosu.', 'Keeps VOX transmitting for this long after you finish speaking.'],
    'MIC GAIN': ['Koryguje wzmocnienie mikrofonu podczas nadawania w krokach co 0,5 dB.', 'Adjusts transmit microphone gain in 0.5 dB steps.'],
    'MIC METER': ['Podczas nadawania pokazuje poziom mikrofonu w miejscu S-metru na używanej stronie.', 'Shows the microphone level in place of the S-meter on the transmitting side.'],
    REGION: ['Wybiera regionalny plan pasm używany przez ograniczenia nadawania.', 'Selects the regional band plan used by the transmit limits.'],
    'TX LOCK': ['Określa zakresy częstotliwości dopuszczone do nadawania.', 'Controls which frequency ranges allow transmission.'],
  },
  audio: {
    'TOT SOUND': ['Głośnik sygnalizuje zakończenie nadawania przez limit TOT.', 'The speaker beeps when the TX timeout ends transmission.'],
    VOLUME: ['Ustawia głośność głośnika radia.', 'Sets the radio speaker volume.'],
    BEEP: ['Włącza lub wycisza dźwięk klawiszy.', 'Turns key sounds on or off.'],
    'KEY SOUND': ['Wybiera cichy klik lub ton klawiszy, gdy dźwięki są włączone.', 'Chooses a quiet click or a tone when key sounds are enabled.'],
    SIDETONE: ['Wybiera, które tony DTMF słychać lokalnie w głośniku.', 'Selects which DTMF tones are audible on the radio speaker.'],
    'DTMF RX': ['Włącza dekodowanie i wyświetlanie znaków DTMF z odbieranej rozmowy.', 'Decodes and displays DTMF digits present in received audio.'],
    'DTMF HOLD': ['Czas wyświetlania odebranych znaków DTMF.', 'Sets how long received DTMF digits remain on screen.'],
  },
  display: {
    LANGUAGE: ['Zmienia język menu, objaśnień i komunikatów samego radia.', 'Changes the language of menus, help and messages on the radio.'],
    BACKLIGHT: ['Czas podświetlenia po ostatniej aktywności. Uśpienie radia może wygasić ekran wcześniej.', 'Sets how long the backlight stays on after activity. Radio sleep can turn off the screen sooner.'],
    'SHOW A AS': ['Wybiera, czy ekran pokazuje nazwę, częstotliwość lub numer kanału na stronie A.', 'Shows the name, frequency or memory number on side A.'],
    'SHOW B AS': ['Wybiera, czy ekran pokazuje nazwę, częstotliwość lub numer kanału na stronie B.', 'Shows the name, frequency or memory number on side B.'],
    'S-METER': ['Pokazuje jednostki S, poziom w dBm, oba wskazania lub sam pasek sygnału.', 'Shows S-units, dBm, both values or just the signal bar.'],
    'S-METER RATE': ['Uśrednia odczyt S-metru, dBm i skalę ekranu głównego w przedziale 100–1000 ms. Bieżące pokazuje aktualny odczyt.', 'Averages S-units, dBm and the main-screen scale over 100–1000 ms. Live uses the current level.'],
    'SINGLE VFO VIEW': ['W trybie Jedno VFO wybiera ekran klasyczny, historię odbioru i nadawania albo historię z wykresem dBm z ostatnich 60 sekund.', 'In Single VFO, choose the classic screen, receive and transmit history, or history with a 60-second dBm graph.'],
    'DAYLIGHT DISPLAY': ['Włącza białe tło i ciemne napisy na ekranie głównym i w menu. Skrót przypiszesz w Mapie klawiszy w radiu.', 'Uses a white background and dark text on the main screen and menus. Assign a shortcut in the radio’s Button Map.'],
    'CHANNEL TAGS': ['Styl Delikatny używa stonowanego tła. W widoku dwóch VFO opcja Wył. powiększa nazwę i skalę S-metru, a moc H/L pokazuje z prawej.', 'Subtle uses a faint background. In the two-VFO layout, Off enlarges the name and S-meter track and displays H/L on the right.'],
    'VFO HIGHLIGHT': ['Tło wyróżnia stronę wybraną przyciskiem A/B. Oba VFO mają pełną jasność, a kolory odbioru i nadawania sygnalizują aktywność.', 'Background highlights the side selected with A/B. Both VFOs stay at full brightness, with receive and transmit colours showing activity.'],
    'MENU TEXT': ['Wybiera standardowe lub duże nazwy pozycji na listach menu radia. Długa zaznaczona nazwa przewija się automatycznie.', 'Sets standard or large labels in radio menu lists. A long highlighted label scrolls automatically.'],
    'RADIO NAME': ['Ustawia napis widoczny przy uruchomieniu, gdy ekran startowy jest w trybie tekstowym.', 'Sets the text shown at startup when the startup screen uses text.'],
    'BOOT SCREEN': ['Wybiera tekst z nazwą i baterią, logo projektu, własny obraz lub przejście od razu do VFO.', 'Shows the radio name and battery, the project logo, a custom image, or goes straight to the VFO display.'],
    'MENU EXIT': ['Czas bezczynności, po którym radio wychodzi z menu na ekran główny.', 'Returns to the main screen after this long without a key press.'],
  },
  power: {
    BATTERY: ['Wybiera sposób wyświetlania baterii, np. ikonę, procent lub napięcie.', 'Chooses the battery display, for example an icon, percentage or voltage.'],
    'BAT SAVE': [
      'Po 10 s bezczynności na ekranie głównym radio nasłuchuje przez 100 ms. Potem wyłącza odbiornik na 100 ms (1:1), 200 ms (1:2) lub 400 ms (1:4). Dłuższe przerwy ograniczają pobór energii odbiornika i zwiększają ryzyko ucięcia początku rozmowy lub pominięcia krótkiego wywołania.',
      'After 10 s of idle time on the main screen, the receiver listens for 100 ms and switches off for 100 ms (1:1), 200 ms (1:2), or 400 ms (1:4). Longer pauses reduce receiver power use and increase the chance of clipping speech or missing a short call.',
    ],
    SLEEP: [
      'Ustala czas bezczynności do uśpienia. W uśpieniu ekran gaśnie, a wolny odbiornik robi przerwy po 3 s i nasłuchuje przez 200 ms. Budzi go klawisz, PTT, podłączenie ładowarki lub sygnał, który otworzy blokadę szumów w oknie nasłuchu. Początek rozmowy może zostać ucięty.',
      'Sets the idle timeout for sleep. The screen turns off and an available receiver rests for 3 s, then listens for 200 ms. A key, PTT, plugging in the charger, or a signal that opens the squelch during a listen window wakes the radio. The start of a call may be missed.',
    ],
    'CHG SLEEP': [
      'Po wyłączeniu radio podczas wykrytego ładowania pozostaje w czuwaniu i pomija przerwy oszczędzania baterii. Polecenie UŚPIJ TERAZ nadal działa z menu radia.',
      'When off, the radio stays awake and skips battery-save pauses while it detects charging. SLEEP NOW still works from the radio menu.',
    ],
    'AWAKE LED': ['Wybiera błysk zielonej diody, podświetlenia albo obu w czuwaniu.', 'Flashes the green LED, the backlight or both in standby.'],
    'LED INTERVAL': ['Odstęp między błyskami w czuwaniu i przypomnieniami o słabej baterii.', 'Sets the interval between standby flashes and low-battery reminders.'],
    'LOW BATTERY LED': ['Przy niskim stanie baterii radio sygnalizuje to dwoma czerwonymi błyskami w czuwaniu.', 'Signals a low battery with two red flashes in standby.'],
  },
  keys: {
    'AUTO LOCK': ['Blokuje klawiaturę automatycznie po okresie bezczynności.', 'Locks the keyboard automatically after inactivity.'],
    'LOCK PTT': ['Obejmuje przyciski nadawania PTT blokadą klawiatury.', 'Includes the PTT buttons when the keyboard is locked.'],
    '= PRESS': ['Przypisuje akcję do pojedynczego naciśnięcia klawisza =.', 'Assigns an action to one press of the = key.'],
    '= DOUBLE': ['Przypisuje akcję do dwóch szybkich naciśnięć klawisza =.', 'Assigns an action to two quick presses of the = key.'],
    '= HOLD': ['Przypisuje akcję do przytrzymania klawisza =.', 'Assigns an action to holding the = key.'],
    'LAMP PRESS': ['Ustala akcję klawisza latarki na ekranie głównym.', 'Sets what the flashlight key does on the main screen.'],
    'A/B HOLD': ['Przypisuje akcję do przytrzymania A/B.', 'Assigns an action to holding A/B.'],
    'V/M HOLD': ['Przypisuje akcję do przytrzymania V/M.', 'Assigns an action to holding V/M.'],
    'MENU HOLD': ['Przypisuje akcję do przytrzymania MENU.', 'Assigns an action to holding MENU.'],
  },
  connection: {
    BLUETOOTH: ['Włącza połączenia Bluetooth. Wyłączenie tej opcji może rozłączyć bieżącą sesję Bluetooth.', 'Enables Bluetooth connections. Turning this off can disconnect the current Bluetooth session.'],
  },
  apps: {
    'FM RADIO STATION': ['Częstotliwość odbiornika radia FM w MHz.', 'The FM broadcast receiver frequency in MHz.'],
    'FM RADIO VOLUME': ['Głośność odbiornika radia FM.', 'The FM broadcast receiver volume.'],
    'APRS FREQUENCY': ['Częstotliwość aplikacji APRS. Wybierz PL/EU (144,800 MHz), AUTO według regionu lub wpisz częstotliwość w MHz.', 'APRS app frequency. Select PL/EU (144.800 MHz), AUTO from the region, or enter a frequency in MHz.'],
    'APRS CALL SIGN': ['Znak wywoławczy stacji używany w APRS.', 'The station call sign used by APRS.'],
    'APRS SSID': ['Numer od 0 do 15 dołączany do znaku wywoławczego, np. SQ3A-7.', 'The number from 0 to 15 attached to the call sign, for example SQ3A-7.'],
    'APRS ICON': ['Symbol, którym aplikacje APRS oznaczają stację na mapie.', 'The symbol APRS clients use to mark the station on a map.'],
    'APRS BEACON': ['Odstęp wysyłania ramek pozycji podczas pracy aplikacji APRS.', 'Interval between position reports while the APRS app is running.'],
    'APRS LATITUDE': ['Szerokość geograficzna w stopniach dziesiętnych. Wartości ujemne oznaczają półkulę południową.', 'Latitude in decimal degrees. Negative values are south.'],
    'APRS LONGITUDE': ['Długość geograficzna w stopniach dziesiętnych. Wartości ujemne oznaczają zachód.', 'Longitude in decimal degrees. Negative values are west.'],
    'APRS POSITION': ['Szerokość i długość w stopniach dziesiętnych, rozdzielone przecinkiem.', 'Latitude and longitude in decimal degrees, separated by a comma.'],
  },
};

const byName = new Map(Object.entries(guide).flatMap(([group, entries]) =>
  Object.entries(entries).map(([name, text]) => [name, { group, text }])));
const fallbackGroup = { CHANNEL: 'channel', SCAN: 'watch', TRANSMIT: 'transmit', 'BUTTON MAP': 'keys', BLUETOOTH: 'connection', APPS: 'apps' };

export function radioSetting(name, section, locale) {
  const known = byName.get(name);
  return {
    group: known?.group || (Object.hasOwn(fallbackGroup, section) ? fallbackGroup[section] : 'other'),
    help: known ? known.text[locale === 'pl' ? 0 : 1] : '',
  };
}
