package pl.kosonowski.sq3a.radio;

import java.text.DecimalFormatSymbols;
import java.util.Locale;
import java.util.regex.Pattern;

record RadioState(String wireFrequency, boolean transmitting, int rssi) {
    private static final Pattern CORE = Pattern.compile("\\bfreq ([0-9]{1,4}\\.[0-9]{1,5}) (RX|TX) rssi (-?[0-9]{1,4})(?: |$)");

    static RadioState parse(String reply) {
        var m = CORE.matcher(reply);
        return m.find() ? new RadioState(m.group(1), m.group(2).equals("TX"), Integer.parseInt(m.group(3))) : null;
    }

    String frequency(Locale locale) {
        return wireFrequency.replace('.', DecimalFormatSymbols.getInstance(locale).getDecimalSeparator());
    }
}
