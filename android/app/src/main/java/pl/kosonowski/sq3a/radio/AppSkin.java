package pl.kosonowski.sq3a.radio;

import android.content.Context;
import android.graphics.Color;

import org.json.JSONArray;
import org.json.JSONException;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.Scanner;

final class AppSkin {
    record Preset(String id, String polish, String english, boolean dark, int paper, int surface,
                  int ink, int muted, int border, int accent, int accentInk, int error) { }

    static List<Preset> load(Context context) {
        try (var asset = new Scanner(context.getAssets().open("skins.js"), StandardCharsets.UTF_8.name())) {
            asset.useDelimiter("\\A");
            if (!asset.hasNext()) return List.of();
            String source = asset.next();
            var data = new JSONArray(source.substring(source.indexOf('['), source.lastIndexOf(']') + 1));
            var presets = new ArrayList<Preset>();
            for (int i = 0; i < data.length(); ++i) {
                var skin = data.getJSONObject(i);
                presets.add(new Preset(skin.getString("id"), skin.getString("pl"), skin.getString("en"),
                        skin.getString("mode").equals("dark"), Color.parseColor(skin.getString("paper")),
                        Color.parseColor(skin.getString("surface")), Color.parseColor(skin.getString("ink")),
                        Color.parseColor(skin.getString("muted")), Color.parseColor(skin.getString("control-border")),
                        Color.parseColor(skin.getString("accent")), Color.parseColor(skin.getString("accent-ink")),
                        Color.parseColor(skin.getString("bad"))));
            }
            return List.copyOf(presets);
        } catch (IOException | JSONException | IllegalArgumentException | IndexOutOfBoundsException ignored) {
            return List.of();
        }
    }

    private AppSkin() { }
}
