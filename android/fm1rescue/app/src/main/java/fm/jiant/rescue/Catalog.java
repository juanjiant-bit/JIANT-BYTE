// SPDX-License-Identifier: GPL-3.0-only
// FM-1 Rescue: the published packages of the public installers, read from each site's firmware/versions.json
// (the list web/studio/studio.js rsPublished and android/rescue/fetch_firmware.py read):
//   JIANT BYTE  https://juanjiant-bit.github.io/JIANT-BYTE/firmware/versions.json   {version, file, sha256, ...}
//   JIANT FM    https://juanjiant-bit.github.io/JIANT/firmware/versions.json        {version, file, product}
// BYTE publishes each package's sha256 and it is required; FM publishes none, so an FM download is vouched
// for by its CRCs and checks only (Image.load), and the screen says so. Only https on juanjiant-bit.github.io,
// only plain file names. The network sits behind Fetcher (tests: a mocked one). No Android classes.
package fm.jiant.rescue;

import java.io.IOException;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.LinkedHashMap;
import java.util.List;
import java.util.Map;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

public final class Catalog {
    public interface Fetcher { byte[] get(String url) throws IOException; }

    public static final String BYTE_SITE = "https://juanjiant-bit.github.io/JIANT-BYTE/";
    public static final String FM_SITE = "https://juanjiant-bit.github.io/JIANT/";
    static final int MAX_PER_SITE = 8;
    static final int MAX_PKG = 2 * 1024 * 1024;

    public static final class Entry {
        public final String firmware, version, url, sha256;    // sha256 null: none published
        public Entry(String firmware, String version, String url, String sha256) {
            this.firmware = firmware; this.version = version; this.url = url; this.sha256 = sha256;
        }
        public String name() { return firmware + " " + version.replaceFirst("^(?i)(BYTE|FM) ", ""); }
    }

    private Catalog() {}

    /** Flat JSON objects of string values in an array (all versions.json holds). */
    static List<Map<String, String>> objects(String json) {
        List<Map<String, String>> out = new ArrayList<>();
        Matcher o = Pattern.compile("\\{([^{}]*)\\}").matcher(json);
        while (o.find()) {
            Map<String, String> m = new LinkedHashMap<>();
            Matcher kv = Pattern.compile("\"([A-Za-z0-9_]+)\"\\s*:\\s*\"((?:[^\"\\\\]|\\\\.)*)\"").matcher(o.group(1));
            while (kv.find()) m.put(kv.group(1), kv.group(2));
            out.add(m);
        }
        return out;
    }

    static final Pattern FILE = Pattern.compile("[A-Za-z0-9][A-Za-z0-9._-]{0,80}\\.fwsc");
    static final Pattern SHA = Pattern.compile("[0-9a-f]{64}");

    /** Both sites' lists (a site that fails is logged and left out). */
    public static List<Entry> list(Fetcher f, Uboot.Log log) {
        List<Entry> out = new ArrayList<>();
        String[][] sites = {{"JIANT BYTE", BYTE_SITE}, {"JIANT FM", FM_SITE}};
        for (String[] s : sites) {
            try {
                String json = new String(f.get(s[1] + "firmware/versions.json"), StandardCharsets.UTF_8);
                int n = 0;
                for (Map<String, String> m : objects(json)) {
                    String file = m.get("file"), ver = m.get("version"), sha = m.get("sha256"), st = m.get("status");
                    if (file == null || ver == null || !FILE.matcher(file).matches()) continue;
                    if (st != null && !st.isEmpty() && !st.equals("public")) continue;
                    boolean isByte = s[1].equals(BYTE_SITE);
                    if (isByte && (sha == null || !SHA.matcher(sha).matches())) {
                        log.log(s[0] + " " + ver + ": sin sha256 publicado, se omite");
                        continue;
                    }
                    out.add(new Entry(s[0], ver.replaceAll("[^\\x20-\\x7E]", "?"), s[1] + "firmware/" + file,
                            isByte ? sha : null));
                    if (++n >= MAX_PER_SITE) break;
                }
                log.log(s[0] + ": " + n + " versiones publicadas");
            } catch (IOException e) {
                log.log(s[0] + ": no se pudo bajar la lista (" + e.getMessage() + ")");
            }
        }
        return out;
    }

    /** Downloads one package and checks it as an embedded one (sha256 when published, CRCs, layout, chip key). */
    public static Image fetch(Fetcher f, Entry e) throws IOException, Image.Refused {
        if (!e.url.startsWith(BYTE_SITE + "firmware/") && !e.url.startsWith(FM_SITE + "firmware/"))
            throw new Image.Refused("dirección no permitida: " + e.url);
        byte[] pkg = f.get(e.url);
        if (pkg.length > MAX_PKG) throw new Image.Refused("paquete demasiado grande");
        return Image.load(pkg, e.name(), e.url, e.sha256);
    }
}
