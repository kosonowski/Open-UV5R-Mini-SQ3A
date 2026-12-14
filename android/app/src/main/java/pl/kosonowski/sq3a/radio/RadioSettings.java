package pl.kosonowski.sq3a.radio;

import java.io.IOException;
import java.util.ArrayList;
import java.util.List;
import java.util.Locale;
import java.util.regex.Pattern;

final class RadioSettings {
    record Row(int id, String kind, int min, int max, String name, String value) {}
    private static final Pattern SECTION = Pattern.compile("sec ([0-9]{1,3}) [0-9]{1,3} .+");
    private static final Pattern SETTING = Pattern.compile("set ([0-9]{1,5}) (list|text|num|dec|step) (-?[0-9]{1,8}) (-?[0-9]{1,8}) ([^|]+)\\|(.*)");

    static List<Row> read(RadioSession session) throws IOException {
        List<Row> result = new ArrayList<>();
        for (String line : session.command("set")) {
            var m = SECTION.matcher(line);
            if (!m.matches()) continue;
            for (int offset = 0; offset < 120; offset += 6) {
                var response = session.command("set sec " + m.group(1) + " " + offset);
                for (String item : response) {
                    Row row = parse(item);
                    if (row != null) result.add(row);
                }
                if (!response.contains("more")) break;
            }
        }
        return result;
    }

    static Row parse(String line) {
        var m = SETTING.matcher(line);
        return m.matches() ? new Row(Integer.parseInt(m.group(1)), m.group(2), Integer.parseInt(m.group(3)),
                Integer.parseInt(m.group(4)), m.group(5), m.group(6)) : null;
    }

    static List<String> options(RadioSession session, Row row) throws IOException {
        List<String> result = new ArrayList<>();
        while (result.size() < Math.min(row.min(), 256)) {
            var reply = session.command("set opt " + row.id() + " " + result.size());
            for (String line : reply) {
                if (line.startsWith("opt ")) result.addAll(List.of(line.substring(4).split("\\|", -1)));
            }
            if (!reply.contains("more")) return result;
            if (reply.stream().noneMatch(line -> line.startsWith("opt "))) break;
        }
        throw new IOException("Incomplete radio options");
    }

    static String position(double latitude, double longitude) {
        if (!Double.isFinite(latitude) || !Double.isFinite(longitude) || Math.abs(latitude) > 90 || Math.abs(longitude) > 180) {
            throw new IllegalArgumentException("Coordinates outside range");
        }
        return String.format(Locale.ROOT, "%.5f,%.5f", latitude, longitude);
    }

    static String writePosition(RadioSession session, double latitude, double longitude) throws IOException {
        // Discover the atomic setting. Older builds cannot safely write a coordinate pair in one transaction.
        for (Row row : read(session)) {
            if (!row.name().equals("APRS POSITION") || !row.kind().equals("text")) continue;
            for (String line : session.command("set put " + row.id() + " " + position(latitude, longitude))) {
                Row saved = parse(line);
                if (saved != null && saved.id() == row.id() && saved.name().equals(row.name())) return saved.value();
            }
            throw new IOException("Position confirmation missing");
        }
        throw new RadioSession.Refusal("gps-unsupported");
    }
}
