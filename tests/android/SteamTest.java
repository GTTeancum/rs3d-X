package org.rs3d.game;

import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.Path;

/** SteamCopy with made-up homes. */
public class SteamTest {
    private static int bad;

    private static void write(Path file, String text) throws IOException {
        Files.createDirectories(file.getParent());
        Files.writeString(file, text);
    }

    private static void install(Path library, int state) throws IOException {
        write(library.resolve("steamapps/appmanifest_455910.acf"),
            "\"AppState\"\n{\n\t\"appid\"\t\t\"455910\"\n\t\"StateFlags\"\t\t\"" + state + "\"\n\t\"installdir\"\t\t\"Some Game 3D\"\n}\n");
        write(library.resolve("steamapps/common/Some Game 3D/ROGUE/BUNDLE.000"), "abc");
    }

    private static void check(String what, boolean ok) {
        System.out.println((ok ? "ok   " : "BAD  ") + what);
        if (!ok)
            bad++;
    }

    private static boolean reads(File homes) throws IOException {
        SteamCopy s = SteamCopy.find(homes);
        if (s == null)
            return false;
        Source.Entry rogue = s.list(null).get(0), file = s.list(rogue).get(0);
        try (InputStream in = s.open(file)) {
            return rogue.folder && rogue.name.equals("ROGUE") && !file.folder && file.size == 3 && new String(in.readAllBytes()).equals("abc");
        }
    }

    public static void main(String[] args) throws IOException {
        Path top = Path.of(args[0]);
        check("no homes", SteamCopy.find(top.resolve("none").toFile()) == null && SteamCopy.steams(top.resolve("none").toFile()).isEmpty());

        Path a = top.resolve("a"), steam = a.resolve("me/.local/share/Steam");
        write(steam.resolve("steamapps/libraryfolders.vdf"), "\"libraryfolders\"\n{\n\t\"0\"\n\t{\n\t\t\"path\"\t\t\"" + steam + "\"\n\t}\n}\n");
        check("Steam without the game", SteamCopy.steams(a.toFile()).size() == 1 && SteamCopy.find(a.toFile()) == null);
        install(steam, 1026);
        check("still downloading", SteamCopy.find(a.toFile()) == null);
        install(steam, 4);
        check("installed", reads(a.toFile()));
        install(steam, 6);
        check("installed, an update waits", reads(a.toFile()));

        Path b = top.resolve("b"), card = top.resolve("a \"card\"");
        write(b.resolve("me/.local/share/Steam/steamapps/libraryfolders.vdf"),
            "\"libraryfolders\"\n{\n\t\"1\"\n\t{\n\t\t\"path\"\t\t\"" + card.toString().replace("\"", "\\\"") + "\"\n\t}\n}\n");
        install(card, 4);
        check("in a second library", reads(b.toFile()));
        System.exit(bad == 0 ? 0 : 1);
    }
}
