// SPDX-License-Identifier: GPL-3.0-only
// FM-1 Rescue: a firmware it can write, out of a published JIANT FM or JIANT BYTE package (.fwsc), with
// the steps and checks of JIANT FM's rescue (android/rescue RescueImage.java, rescue/builder.js
// checkPackage, android/rescue/fetch_firmware.py): the 20 marker bytes out, the UFW header and entry list
// checked by CRC16, every entry's data CRC16 checked, identity FM-1_9xx, Felucca's loader mark, flash.bin
// exactly 0x93000 (the app area 0x4000..0x92FFF, the same for FM and BYTE), the chip key its head was made
// for. Plus the JieLi flash head parser (web/fm1pkg.js Package.parseFlash) for the FM-1's own head.
// No Android classes: test/ runs it on a computer.
package fm.jiant.rescue;

import java.io.ByteArrayOutputStream;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Image {
    public static final int FW_START = 0x4000;
    public static final int FW_END = 0x93000;
    public static final int FW_LEN = FW_END - FW_START;
    /** The Bluetooth segment's window (hal/fm1_flash.h FL_EXT_*, firmware/loader/ldr_core.c LDR_BT_*): FM and BYTE. */
    public static final int BT_LO = 0xEA000, BT_HI = 0xFC000;
    static final int BT_MAGIC = 0x3154424A;               // "JBT1"

    public static final String LOADER_ASSET = "wl82loader.bin";
    public static final String LOADER_SHA256 = "d41da6126760c9d66660bcc0cac8d27d221806c5e369a8036921efe68dca5376";

    /** The packages inside the APK: {asset, name, package sha256}. Both taken from the public installers. */
    public static final String[][] EMBEDDED = {
        {"JIANT-B1T3-v1.9.6-1e14d91.fwsc", "JIANT BYTE v1.9.6 (1e14d91)",
         "8bd005f9dfed14fa269ea99ae50e565dfa8f5957972a40a5cb2d707f2cf9c903"},
        {"felucca-V10.9.55.fwsc", "JIANT FM V10.9.55",
         "03e8101eb2632aa8ab0c9de7f05259d3b65220a18611830d0e769cbf2755e709"},
    };

    /** Firmware-area hashes the diagnosis can name. */
    static final String[][] KNOWN_REGIONS = {
        {"47dba29901e04bb18e3f158cb1271f2cbb77e251b9c77690af7dbabe7ef1d316", "JIANT BYTE v1.2.1"},
        {"bffba8a55b919106f7c9d9afa283892eeea3fbf7f39ce74748386532144a428b", "JIANT BYTE v1.4 (9424aaa)"},
        {"367993f1734a519a863473088a922845dd4c0a5fc504e1e6bec4bca46b4d90ee", "JIANT BYTE v1.4.1"},
        {"ea8ab624059a4f4e89edbd054614e9aee6b4c8a37deef2be55e249692a5b55c5", "JIANT FM V10.8.82"},
        {"aaa089aca48353689cc17bfddd58bd3516faa54aa8ba099c18a8bfa2c71bc409", "JIANT BYTE v1.9.6"},
        {"1ec5ee4ffb941382bf106ae336cb8446dc52c1380a7a74af3601d6206363ce96", "JIANT FM V10.9.55"},
        {"6edf3c37fb5bbbc33607c89375ee024d5477c17914d72221c8c68e58a8255686", "M-VAVE V15 oficial"},
    };
    /** Firmware areas this app refuses to write: JIANT BYTE v1.4 / v1.4.1 (reports of crashes at boot and at install,
     *  the reason the public site rolled back to v1.2.1). */
    static final String[] REFUSED_REGIONS = {
        "bffba8a55b919106f7c9d9afa283892eeea3fbf7f39ce74748386532144a428b",
        "367993f1734a519a863473088a922845dd4c0a5fc504e1e6bec4bca46b4d90ee",
    };
    /** M-VAVE's V15 head (the one inside every JIANT package's flash.bin). The only head verified here. */
    public static final String V15_HEAD_SHA256 = "53144a0a192b505e30cbdba2477c9771a05564cd7b6441ca12e85f16ca88b077";

    public static final class Refused extends Exception {
        public Refused(String m) { super(m); }
    }

    public final String name;          // "JIANT BYTE v1.2.1 (b0cf443)"
    public final String source;        // "integrado" or the URL
    public final String identity;
    public final String pkgSha256, regionSha256;
    public final boolean hashPublished;   // the package's sha256 matched a published / pinned one
    public final byte[] region;        // 0x8F000 bytes, flash 0x4000..0x92FFF
    public final byte[] bt;            // bt.bin, or null (written only on request, at 0xEA000)
    public final boolean hasC2;        // c2.bin (second code segment): never written by this app
    public final int chipKey;

    private Image(String name, String source, Parsed p, String pkgSha, boolean published, byte[] region, int key) {
        this.name = name; this.source = source; this.identity = p.identity; this.pkgSha256 = pkgSha;
        this.hashPublished = published; this.region = region; this.regionSha256 = sha256(region);
        this.bt = p.bt; this.hasC2 = p.c2; this.chipKey = key;
    }

    // ---------------------------------------------------------------- helpers

    public static String sha256(byte[] d) {
        try {
            byte[] h = MessageDigest.getInstance("SHA-256").digest(d);
            StringBuilder s = new StringBuilder();
            for (byte b : h) s.append(String.format("%02x", b & 0xFF));
            return s.toString();
        } catch (Exception e) {
            throw new IllegalStateException(e);
        }
    }

    static int crc16(byte[] d, int off, int len) { return Uboot.crc16(d, off, len, 0); }

    /** JieLi "ENC" cipher (jl_enc_cipher, key 0xFFFF): an XOR stream, the same call both ways. */
    static byte[] jlEnc(byte[] src, int off, int len) {
        byte[] out = Arrays.copyOfRange(src, off, off + len);
        int k = 0xFFFF;
        for (int i = 0; i < out.length; i++) {
            out[i] ^= (byte) k;
            k = ((k << 1) ^ ((k & 0x8000) != 0 ? 0x1021 : 0)) & 0xFFFF;
        }
        return out;
    }

    static int u16(byte[] p, int o) { return (p[o] & 0xFF) | (p[o + 1] & 0xFF) << 8; }
    static int u32(byte[] p, int o) { return u16(p, o) | u16(p, o + 2) << 16; }

    private static boolean contains(byte[] hay, byte[] needle) {
        outer:
        for (int i = 0; i + needle.length <= hay.length; i++) {
            for (int k = 0; k < needle.length; k++) if (hay[i + k] != needle[k]) continue outer;
            return true;
        }
        return false;
    }

    public static void checkLoader(byte[] loader) throws Refused {
        if (loader.length != Uboot.LOADER_SIZE || !sha256(loader).equals(LOADER_SHA256))
            throw new Refused("wl82loader.bin dañado (sha256)");
    }

    // ---------------------------------------------------------------- a package

    /**
     * A JIANT FM / BYTE package, checked. wantSha: the sha256 it must have (embedded, or BYTE's versions.json), or
     * null when none is published (JIANT FM's versions.json): then only the CRCs vouch for it.
     */
    public static Image load(byte[] pkg, String name, String source, String wantSha) throws Refused {
        String sha = sha256(pkg);
        if (wantSha != null && !sha.equalsIgnoreCase(wantSha))
            throw new Refused(name + ": sha256 " + sha.substring(0, 12) + "… no es el publicado " + wantSha.substring(0, 12) + "…");
        Parsed p = parse(pkg);
        if (!p.identity.matches("FM-1_9\\d\\d")) throw new Refused(name + ": identidad " + p.identity + " (no es JIANT, FM-1_9xx)");
        if (!contains(pkg, "FELUCCA-LOADER-1".getBytes(StandardCharsets.US_ASCII)))
            throw new Refused(name + ": paquete sin el loader de JIANT");
        if (p.flash.length != FW_END) throw new Refused(name + ": flash.bin no mide 0x93000 (otra distribución de la flash)");
        byte[] region = Arrays.copyOfRange(p.flash, FW_START, FW_END);
        boolean blank = true;
        for (byte b : region) if (b != (byte) 0xFF && b != 0) { blank = false; break; }
        if (blank) throw new Refused(name + ": la zona del firmware está vacía");
        String rs = sha256(region);
        for (String bad : REFUSED_REGIONS)
            if (bad.equals(rs)) throw new Refused(name + ": versión retirada (no arranca en algunos FM-1); elegí otra");
        Head h = parseHead(Arrays.copyOfRange(p.flash, 0, FW_START));
        if (!h.ok) throw new Refused(name + ": cabecera del paquete: " + h.error);
        if (h.appDir != FW_START) throw new Refused(name + ": la app del paquete no empieza en 0x4000");
        if (p.bt != null) {
            if (p.bt.length <= 32 || p.bt.length > BT_HI - BT_LO) throw new Refused(name + ": bt.bin de tamaño inválido");
            if (u32(p.bt, 0) != BT_MAGIC) throw new Refused(name + ": bt.bin sin la marca JBT1");
        }
        return new Image(name, source, p, sha, wantSha != null, region, h.chipKey);
    }

    /** A .fwsc taken apart (no policy checks: load() makes them). */
    public static final class Parsed {
        public String identity;
        public byte[] flash, bt;
        public boolean c2;
    }

    /** The 20 marker bytes out, the UFW header and entry list checked, every entry's data CRC16 checked. */
    public static Parsed parse(byte[] pkg) throws Refused {
        final int BLOCK = 0x2F, MARKED = 20, NO_CHAR = 0x7D, stride = BLOCK + 1, head = stride * MARKED;
        if (pkg.length < head + 0x400) throw new Refused("paquete demasiado corto");
        ByteArrayOutputStream img = new ByteArrayOutputStream(pkg.length);
        StringBuilder id = new StringBuilder();
        for (int i = 0; i < MARKED; i++) {
            img.write(pkg, i * stride, BLOCK);
            int m = pkg[i * stride + BLOCK] & 0xFF;
            if (m != NO_CHAR) id.append((char) ((m - i - 1) & 0xFF));
        }
        img.write(pkg, head, pkg.length - head);
        byte[] image = img.toByteArray();
        byte[] hdr = jlEnc(image, 0, 0x40);
        if (crc16(hdr, 2, 0x3E) != u16(hdr, 0)) throw new Refused("paquete: CRC de la cabecera UFW");
        int nent = u16(hdr, 8);
        if (nent == 0 || nent > 11) throw new Refused("paquete: " + nent + " entradas");
        if (crc16(image, 0x40, nent * 0x50) != u16(hdr, 2)) throw new Refused("paquete: CRC de las entradas");
        Parsed p = new Parsed();
        p.identity = id.toString();
        for (int i = 0; i < nent; i++) {
            byte[] e = jlEnc(image, 0x40 + i * 0x50, 0x50);
            int type = u16(e, 0);
            long o = u32(e, 8) & 0xFFFFFFFFL, n = u32(e, 12) & 0xFFFFFFFFL;
            if (o + n > image.length) throw new Refused("paquete: una entrada se sale del archivo");
            if (crc16(image, (int) o, (int) n) != u16(e, 4)) throw new Refused("paquete: CRC de la entrada " + type);
            byte[] data = Arrays.copyOfRange(image, (int) o, (int) (o + n));
            if (type == 0) p.flash = data;
            if (type == 200) p.bt = data;
            if (type == 201) p.c2 = true;
        }
        if (p.flash == null) throw new Refused("paquete sin flash.bin");
        return p;
    }

    // ---------------------------------------------------------------- a JieLi flash head (0x0000..0x3FFF)

    public static final class Head {
        public boolean ok;
        public String error = "";
        public int chipKey = -1;
        public long appDir = -1;
        public final List<String> entries = new ArrayList<>();
    }

    /** isd_config.ini's chip key (web/fm1pkg.js chipkeyDecode). */
    static int chipkeyDecode(byte[] d, int o) {
        int sum = 0;
        for (int i = 0; i < 16; i++) sum += d[o + i] & 0xFF;
        sum &= 0xFF;
        sum = sum >= 0xE0 ? 0xAA : sum <= 0x10 ? 0x55 : sum;
        int k = 0;
        for (int i = 0; i < 16; i++) if (((d[o + 16 + i] ^ d[o + 15 - i]) & 0xFF) < sum) k |= 1 << i;
        return k;
    }

    /** The flash header and its 32-byte entries (each JieLi-ENC'd, CRC16-checked) up to the last one. */
    public static Head parseHead(byte[] head) {
        Head h = new Head();
        if (head.length < 0x4000) { h.error = "cabecera corta"; return h; }
        byte[] fh = jlEnc(head, 0, 32);
        if (crc16(fh, 2, 30) != u16(fh, 0)) { h.error = "CRC de la cabecera de flash no coincide"; return h; }
        for (int off = 32, n = 0; ; off += 32, n++) {
            if (off + 32 > 0x4000 || n > 64) { h.error = "lista de entradas sin final"; return h; }
            byte[] e = jlEnc(head, off, 32);
            if (crc16(e, 2, 30) != u16(e, 0)) { h.error = String.format("CRC de la entrada en %04X", off); return h; }
            long o = u32(e, 4) & 0xFFFFFFFFL;
            int flags = e[12] & 0xFF, index = u16(e, 14);
            int z = 16;
            while (z < 32 && e[z] != 0) z++;
            String name = new String(e, 16, z - 16, StandardCharsets.ISO_8859_1);
            h.entries.add(String.format("%s @%06X", name, o));
            if (name.equals("isd_config.ini") && o + 34 <= head.length) {
                if (crc16(head, (int) o, 32) == u16(head, (int) o + 32)) h.chipKey = chipkeyDecode(head, (int) o);
            }
            if (flags == 0x81 && name.equals("app_dir_head") && h.appDir < 0) h.appDir = o;
            if (index != 0) break;
        }
        if (h.chipKey < 0) { h.error = "isd_config.ini no encontrado o dañado"; return h; }
        if (h.appDir < 0) { h.error = "app_dir_head no encontrado"; return h; }
        h.ok = true;
        return h;
    }

    static String regionName(String sha) {
        for (String[] k : KNOWN_REGIONS) if (k[0].equals(sha)) return k[1];
        return null;
    }
}
