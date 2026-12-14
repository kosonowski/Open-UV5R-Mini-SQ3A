package pl.kosonowski.sq3a.radio;

import java.util.Arrays;
import java.util.Base64;

/** 8×8 tiles, palette and packing from src/app/monpic.h. */
final class RadioPicture {
    private final int[][] colors = new int[256][4];
    private final byte[][] tiles = new byte[256][16];
    private final int[] palette = new int[16];

    RadioPicture() { Arrays.fill(palette, 0xff000000); }

    boolean apply(String line) {
        if (line.startsWith("p") && line.length() == 65) {
            for (int i = 0; i < palette.length; i++) {
                int value = hex(line, 1 + 4 * i, 5 + 4 * i);
                if (value < 0) return false;
                palette[i] = 0xff000000 | (value >> 11) * 255 / 31 << 16
                        | (value >> 5 & 63) * 255 / 63 << 8 | (value & 31) * 255 / 31;
            }
            return true;
        }
        if (!line.startsWith("t ")) return false;
        boolean updated = false;
        for (String token : line.substring(2).split(" +")) updated |= tile(token);
        return updated;
    }

    private boolean tile(String token) {
        if (token.length() != 3 && token.length() != 15 && token.length() != 28) return false;
        int index = hex(token, 0, 2);
        if (index < 0) return false;
        int color = hex(token, 2, token.length() == 15 ? 4 : token.length() == 3 ? 3 : 6);
        if (color < 0) return false;
        if (token.length() == 3) {
            Arrays.fill(colors[index], color);
            Arrays.fill(tiles[index], (byte)0);
            return true;
        }
        boolean mono = token.length() == 15;
        byte[] decoded;
        try { decoded = Base64.getDecoder().decode(token.substring(mono ? 4 : 6)); }
        catch (IllegalArgumentException ex) { return false; }
        if (decoded.length != (mono ? 8 : 16)) return false;
        if (mono) {
            colors[index][0] = color & 15;
            colors[index][1] = color >> 4;
            for (int row = 0; row < 8; row++) {
                int bitmap = 0;
                for (int x = 0; x < 8; x++) bitmap |= ((decoded[row] >> x) & 1) << (2 * x);
                tiles[index][2 * row] = (byte)bitmap;
                tiles[index][2 * row + 1] = (byte)(bitmap >>> 8);
            }
        } else {
            for (int k = 0; k < 4; k++) colors[index][k] = (color >> (4 * k)) & 15;
            tiles[index] = decoded;
        }
        return true;
    }

    private static int hex(String text, int start, int end) {
        int result = 0;
        for (int i = start; i < end; i++) {
            int digit = Character.digit(text.charAt(i), 16);
            if (digit < 0) return -1;
            result = result * 16 + digit;
        }
        return result;
    }

    void draw(int[] pixels) {
        for (int y = 0; y < 128; y++) {
            for (int x = 0; x < 128; x++) {
                int tile = (y >> 3) * 16 + (x >> 3);
                int packed = tiles[tile][(y & 7) * 2 + ((x >> 2) & 1)];
                pixels[y * 128 + x] = palette[colors[tile][(packed >> (2 * (x & 3))) & 3]];
            }
        }
    }
}
