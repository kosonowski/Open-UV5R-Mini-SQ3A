package pl.kosonowski.sq3a.radio;

import android.content.Context;

import org.json.JSONException;
import org.json.JSONObject;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.Objects;
import java.util.Scanner;

final class RadioLabels {
    private final JSONObject dictionary;

    RadioLabels(Context context) {
        JSONObject translated = new JSONObject();
        if ("pl".equals(context.getResources().getConfiguration().getLocales().get(0).getLanguage())) {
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

    String display(RadioSettings.Row row) {
        return get(row.name()) + " · " + (row.kind().equals("text") ? row.value() : get(row.value()));
    }
}
