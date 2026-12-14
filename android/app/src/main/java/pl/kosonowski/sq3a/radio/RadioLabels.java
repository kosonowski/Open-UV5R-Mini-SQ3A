package pl.kosonowski.sq3a.radio;

import android.content.Context;

import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.text.DecimalFormatSymbols;
import java.util.Locale;
import java.util.Objects;
import java.util.Scanner;
import java.util.regex.Pattern;

final class RadioLabels {
    private static final Pattern MEASUREMENT = Pattern.compile("([+-]?[0-9]+(?:\\.[0-9]+)?) ?(MHZ|KHZ|HZ|MIN|MS|S)?");
    private final JSONObject dictionary;
    private final Locale locale;

    RadioLabels(Context context) {
        locale = context.getResources().getConfiguration().getLocales().get(0);
        JSONObject translated = new JSONObject();
        if ("pl".equals(locale.getLanguage())) {
            try (var source = new Scanner(context.getAssets().open("radio-labels-pl.js"), StandardCharsets.UTF_8.name())) {
                source.useDelimiter("\\A");
                String content = source.hasNext() ? source.next() : "";
                int start = content.indexOf('{'), end = content.lastIndexOf('}');
                if (start >= 0 && end > start) translated = new JSONObject(content.substring(start, end + 1));
            } catch (IOException | JSONException ignored) { /* raw radio labels remain readable */ }
        }
        dictionary = translated;
    }

    String get(String original) { return dictionary.optString(Objects.requireNonNull(original), original); }

    String refusal(String reason, Context context) {
        if (!"pl".equals(locale.getLanguage()) || dictionary.has(reason)) {
            return context.getString(R.string.radio_refused, get(reason));
        }
        android.util.Log.w("SQ3A Radio", "Radio refused: " + reason);
        return context.getString(R.string.radio_refused_unknown);
    }

    String value(String original) {
        String translated = get(original);
        if (!translated.equals(original)) return translated;
        var m = MEASUREMENT.matcher(original);
        if (!m.matches()) return original;
        String number = m.group(1).replace('.', DecimalFormatSymbols.getInstance(locale).getDecimalSeparator());
        return m.group(2) == null ? number : number + " " + get(m.group(2));
    }

    String display(RadioSettings.Row row) {
        return get(row.name()) + " · " + (row.kind().equals("text") ? row.value() : value(row.value()));
    }
}
