package pl.kosonowski.sq3a.radio;

import android.app.Activity;
import android.app.LocaleManager;
import android.content.Context;
import android.content.res.Configuration;
import android.os.Build;
import android.os.LocaleList;

final class AppLanguage {
    private static final String PREFERENCES = "appearance";
    private static final String LANGUAGE = "language";
    static final String POLISH = "pl", ENGLISH = "en", SYSTEM = "";

    static Context attach(Context base) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) return base;
        String language = base.getSharedPreferences(PREFERENCES, Context.MODE_PRIVATE).getString(LANGUAGE, POLISH);
        if (language.isEmpty()) return base;
        var config = new Configuration(base.getResources().getConfiguration());
        config.setLocales(LocaleList.forLanguageTags(language));
        return base.createConfigurationContext(config);
    }

    static void initialize(Activity activity) {
        if (Build.VERSION.SDK_INT < Build.VERSION_CODES.TIRAMISU) return;
        var preferences = activity.getSharedPreferences(PREFERENCES, Context.MODE_PRIVATE);
        if (preferences.getBoolean("migrated", false)) return;
        preferences.edit().putBoolean("migrated", true).apply();
        var manager = activity.getSystemService(LocaleManager.class);
        if (manager.getApplicationLocales().isEmpty()) {
            manager.setApplicationLocales(LocaleList.forLanguageTags(preferences.getString(LANGUAGE, POLISH)));
        }
    }

    static String selected(Activity activity) {
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            var locales = activity.getSystemService(LocaleManager.class).getApplicationLocales();
            return locales.isEmpty() ? SYSTEM : locales.get(0).getLanguage();
        }
        return activity.getSharedPreferences(PREFERENCES, Context.MODE_PRIVATE).getString(LANGUAGE, POLISH);
    }

    static void select(Activity activity, String language) {
        if (language.equals(selected(activity))) return;
        activity.getSharedPreferences(PREFERENCES, Context.MODE_PRIVATE).edit().putString(LANGUAGE, language).apply();
        if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU) {
            activity.getSystemService(LocaleManager.class).setApplicationLocales(LocaleList.forLanguageTags(language));
        } else activity.recreate();
    }
}
