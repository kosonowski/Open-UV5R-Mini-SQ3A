package pl.kosonowski.sq3a.radio;

import java.util.regex.Pattern;

record FskStats(String chip, boolean active, int mode, int syncs, int words, int frames, int bad) {
    private static final Pattern REPLY = Pattern.compile("fsk chip=([0-9A-F]{4}) active=([01]) mode=([01]) "
            + "syncs=([0-9]{1,5}) words=([0-9]{1,5}) frames=([0-9]{1,5}) bad=([0-9]{1,5})");

    static FskStats parse(String line) {
        var m = REPLY.matcher(line);
        if (!m.matches()) return null;
        return new FskStats(m.group(1), m.group(2).equals("1"), Integer.parseInt(m.group(3)), Integer.parseInt(m.group(4)),
                Integer.parseInt(m.group(5)), Integer.parseInt(m.group(6)), Integer.parseInt(m.group(7)));
    }
}
