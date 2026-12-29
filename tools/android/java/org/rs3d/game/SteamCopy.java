package org.rs3d.game;

import java.io.File;
import java.io.FileInputStream;
import java.io.IOException;
import java.io.InputStream;
import java.nio.charset.StandardCharsets;
import java.nio.file.Files;
import java.util.ArrayList;
import java.util.List;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/**
 * The game as Steam installed it on the same device. On SteamOS the apps that Steam starts see its folder under the same path as
 * the system does. Other Android devices have no such folder.
 */
class SteamCopy implements Source {
    private static final int GAME = 455910;
    private final File top;

    private SteamCopy(File top) {
        this.top = top;
    }

    /** Steam's own folders below `homes` ("/home"). */
    static List<File> steams(File homes) {
        List<File> out = new ArrayList<>();
        File[] users = homes.listFiles();
        if (users != null)
            for (File user : users) {
                File steam = new File(user, ".local/share/Steam");
                if (new File(steam, "steamapps").isDirectory())
                    out.add(steam);
            }
        return out;
    }

    /** null: not there, or not all of it yet. */
    static SteamCopy find(File homes) {
        for (File steam : steams(homes)) {
            List<String> libraries = new ArrayList<>();
            libraries.add(steam.getPath());
            libraries.addAll(values(new File(steam, "steamapps/libraryfolders.vdf"), "path"));
            for (String library : libraries) {
                File manifest = new File(library, "steamapps/appmanifest_" + GAME + ".acf");
                List<String> name = values(manifest, "installdir"), state = values(manifest, "StateFlags");
                if (name.isEmpty() || name.get(0).contains("/") || name.get(0).startsWith("."))
                    continue;
                if (state.isEmpty() || !state.get(0).matches("[0-9]{1,9}") || (Integer.parseInt(state.get(0)) & 4) == 0)
                    continue;                            // 4: installed
                File top = new File(library, "steamapps/common/" + name.get(0));
                if (top.isDirectory())
                    return new SteamCopy(top);
            }
        }
        return null;
    }

    private static List<String> values(File file, String key) {
        List<String> out = new ArrayList<>();
        try {
            String text = new String(Files.readAllBytes(file.toPath()), StandardCharsets.UTF_8);
            Matcher m = Pattern.compile("\"" + key + "\"\\s+\"((?:[^\"\\\\]|\\\\.)*)\"", Pattern.CASE_INSENSITIVE).matcher(text);
            while (m.find())
                out.add(m.group(1).replaceAll("\\\\(.)", "$1"));
        } catch (IOException | SecurityException e) {
            // not there
        }
        return out;
    }

    @Override
    public List<Source.Entry> list(Source.Entry folder) throws IOException {
        File[] files = (folder == null ? top : new File(folder.id)).listFiles();
        if (files == null)
            throw new IOException("Steam's folder cannot be read");
        List<Source.Entry> out = new ArrayList<>();
        for (File f : files) {
            Source.Entry e = new Source.Entry();
            e.id = f.getPath();
            e.name = f.getName();
            e.folder = f.isDirectory();
            e.size = f.length();
            out.add(e);
        }
        return out;
    }

    @Override
    public InputStream open(Source.Entry file) throws IOException {
        return new FileInputStream(file.id);
    }
}
