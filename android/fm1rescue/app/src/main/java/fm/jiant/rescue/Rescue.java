// SPDX-License-Identifier: GPL-3.0-only
// FM-1 Rescue: the diagnosis (read only) and the repair of the firmware area 0x4000..0x92FFF with a JIANT FM
// or JIANT BYTE package, after JIANT FM's rescue (rescue/firmware/src/autorescue.c: chip key and flash ID
// checked, the head read and never written, only differing sectors written, each erased, written and read
// back, a final read of the whole area). Additions:
//   - the FM-1's own head is parsed: a damaged head is reported and nothing is written (that needs the
//     RP2040 / computer route); its chip key must be the package's; the app must start at 0x4000;
//   - a head other than M-VAVE's V15 head (e.g. V16's) is valid but "not verified": the caller must say so;
//   - the erase size is proven to be 4 KiB on 0x48000 before anything in the first 64 KiB is erased;
//   - sector 0x4000 (the app's directory) is erased before the rest is written and written last;
//   - optional: the package's Bluetooth segment at 0xEA000 (its whole sectors, the tail 0xFF, as the JIANT
//     update loader writes it), after the main area, each sector verified. The second code segment (c2.bin)
//     is never written: it lies inside the user's store on older layouts.
// No Android classes: test/ runs it on a computer against a simulated FM-1.
package fm.jiant.rescue;

import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;

public final class Rescue {
    public interface Progress { void progress(String phase, int done, int total); }

    public static final int TRIES = 3;
    public static final int NSEC = Image.FW_LEN / Uboot.SECTOR;     // 143
    static final int PROBE_BLOCK = 0x40000, PROBE_SECTOR = 0x48000;

    public static final class Failed extends Exception {
        public final boolean wroteSomething;
        public Failed(String m, boolean wrote) { super(m); wroteSomething = wrote; }
    }

    private final Uboot u;
    private final byte[] loader;
    private final Uboot.Log log;
    public volatile boolean cancel;

    // what the diagnosis found
    public int unitChipKey = -1, unitFlashId = -1;
    public boolean headVerified;          // M-VAVE's V15 head, byte for byte
    public String headSha = "";
    // results of the last repair
    public int sectorsWritten, sectorsSame, verifyRetries, btWritten;
    public final List<Integer> eraseOrder = new ArrayList<>();
    public boolean wroteSomething;
    private boolean probed;

    public Rescue(Uboot u, byte[] loader, Uboot.Log log) {
        this.u = u; this.loader = loader; this.log = log;
    }

    private void checkCancel() throws Failed {
        if (cancel) throw new Failed("cancelado (¿se desconectó el FM-1?)", wroteSomething);
    }

    private static byte[] want(Image img, int addr) {
        int o = addr - Image.FW_START;
        return Arrays.copyOfRange(img.region, o, o + Uboot.SECTOR);
    }

    private static boolean blank(byte[] s) {
        for (byte b : s) if (b != (byte) 0xFF) return false;
        return true;
    }

    // ---------------------------------------------------------------- checks

    public static final class Report {
        public boolean ok;                // the unit can be repaired (with a matching package)
        public final List<String> lines = new ArrayList<>();
        public final List<String> problems = new ArrayList<>();
        public final List<Image> offer = new ArrayList<>();     // the candidates whose chip key matches
        void line(String s) { lines.add(s); }
        void bad(String s) { problems.add(s); lines.add("✗ " + s); }
    }

    /** Boot mode, loader, chip key, flash ID and the head. Nothing is written. */
    private void identify(Report r) throws Uboot.UsbError {
        if (!u.loaderRunning()) {
            u.probe();
            String[] q = u.inquiry();
            r.line("INQUIRY: \"" + q[0] + "\" \"" + q[1] + "\" \"" + q[2] + "\"");
            if (!q[1].toUpperCase().contains("UBOOT")) {
                r.bad("no responde como modo de arranque UBOOT (producto \"" + q[1] + "\")");
                return;
            }
            u.ensureLoader(loader);
        } else {
            r.line("Loader ya en marcha (misma conexión)");
        }
        Uboot.Info i = u.info();
        unitChipKey = i.chipKey;
        unitFlashId = i.flashId;
        r.line(String.format("Clave del chip: %04X %s", i.chipKey, i.chipKey == Uboot.CHIP_KEY ? "✓ (la de todos los FM-1 conocidos)"
                : "(no es 980F: ningún FM-1 conocido la tiene)"));
        r.line(String.format("ID de la flash: %06X, tipo %d %s", i.flashId, i.devType,
                i.flashId == Uboot.FLASH_ID || i.flashId == Uboot.FLASH_ID_ALT ? "✓" : "(se esperaba 856014 o B36014)"));
        if (i.flashId != Uboot.FLASH_ID && i.flashId != Uboot.FLASH_ID_ALT) r.bad("la flash no es la de un FM-1");

        byte[] head = new byte[Image.FW_START];
        for (int a = 0; a < Image.FW_START; a += Uboot.SECTOR) System.arraycopy(u.readSector(a), 0, head, a, Uboot.SECTOR);
        headSha = Image.sha256(head);
        headVerified = headSha.equals(Image.V15_HEAD_SHA256);
        Image.Head h = Image.parseHead(head);
        r.line("Cabecera 0x0000-0x3FFF: sha256 " + headSha.substring(0, 16) + "… — no se toca");
        r.line("  primeros bytes: " + Uboot.hex(head, 0, 16));
        if (!h.ok) {
            r.bad("la cabecera de arranque está dañada (" + h.error + "): este rescate no la puede arreglar."
                    + " Hace falta el método con RP2040 o computadora.");
            return;
        }
        r.line("  entradas: " + String.join(", ", h.entries));
        r.line(headVerified ? "  = cabecera de la V15 de M-VAVE ✓ (verificado)"
                : "  ≠ la de la V15 (p. ej. un FM-1 de fábrica con V16): válida, pero NO verificado con este rescate");
        r.line(String.format("  isd_config: clave %04X; app en 0x%X", h.chipKey, h.appDir));
        if (h.chipKey != i.chipKey) r.bad(String.format("la cabecera es para la clave %04X y el chip tiene %04X", h.chipKey, i.chipKey));
        if (h.appDir != Image.FW_START) r.bad("la cabecera no pone la app en 0x4000");
    }

    /** Step 1, read only: identify, then the firmware area against each candidate, the data and 0xEA000. */
    public Report diagnose(List<Image> candidates, Progress p) throws Uboot.UsbError, Failed {
        Report r = new Report();
        identify(r);
        if (!r.problems.isEmpty()) return r;
        byte[] area = new byte[Image.FW_LEN];
        for (int k = 0; k < NSEC; k++) {
            checkCancel();
            System.arraycopy(u.readSector(Image.FW_START + k * Uboot.SECTOR), 0, area, k * Uboot.SECTOR, Uboot.SECTOR);
            if (p != null) p.progress("Leyendo la zona del firmware", k + 1, NSEC);
        }
        String sha = Image.sha256(area);
        String name = Image.regionName(sha);
        r.line("Zona 0x4000-0x92FFF: sha256 " + sha.substring(0, 16) + "… = " + (name != null ? name : "contenido desconocido/dañado"));
        r.line("  0x4000: " + Uboot.hex(area, 0, 16));
        r.line("Datos 0x93000 (no se tocan): " + Uboot.hex(u.readSector(Image.FW_END), 0, 16));
        byte[] bt = u.readSector(Image.BT_LO);
        r.line("0xEA000 (segmento Bluetooth): " + Uboot.hex(bt, 0, 8) + (Image.u32(bt, 0) == Image.BT_MAGIC ? " (JBT1)" : ""));
        for (Image c : candidates) {
            int same = 0;
            for (int k = 0; k < NSEC; k++)
                if (Arrays.equals(Arrays.copyOfRange(area, k * Uboot.SECTOR, (k + 1) * Uboot.SECTOR), want(c, Image.FW_START + k * Uboot.SECTOR))) same++;
            if (c.chipKey == unitChipKey) {
                r.offer.add(c);
                r.line(String.format("Ofrecido: %s (clave %04X ✓, %d/%d sectores ya iguales)", c.name, c.chipKey, same, NSEC));
            } else {
                r.line(String.format("No ofrecido: %s (paquete para la clave %04X, el chip tiene %04X)", c.name, c.chipKey, unitChipKey));
            }
        }
        if (r.offer.isEmpty()) r.bad("ningún firmware disponible es para la clave de este chip");
        r.ok = r.problems.isEmpty();
        r.line(r.ok ? (headVerified ? "Diagnóstico OK: se puede reparar." : "Diagnóstico OK, pero la cabecera NO está verificada: ver aviso.")
                : "Diagnóstico con problemas: NO reparar.");
        return r;
    }

    // ---------------------------------------------------------------- step 2

    /** Erase, write, read back; up to TRIES times. Only inside the firmware area or the Bluetooth window. */
    private void writeVerified(int addr, byte[] w, boolean bt) throws Failed {
        String last = "";
        for (int t = 1; t <= TRIES; t++) {
            checkCancel();
            try {
                wroteSomething = true;
                eraseOrder.add(addr);
                if (bt) { u.eraseBtSector(addr); u.programBtSector(addr, w); }
                else { u.eraseSector(addr); u.programSector(addr, w); }
                byte[] back = u.readSector(addr);
                if (Arrays.equals(back, w)) {
                    if (bt) btWritten++; else sectorsWritten++;
                    return;
                }
                int diff = 0, first = -1;
                for (int i = 0; i < w.length; i++) if (back[i] != w[i]) { diff++; if (first < 0) first = i; }
                verifyRetries++;
                last = String.format("verificación falló en %06X: %d bytes distintos (primero en +%03X)", addr, diff, first);
            } catch (Uboot.UsbError e) {
                last = String.format("error USB en %06X: %s", addr, e.getMessage());
            }
            log.log("⚠ " + last + (t < TRIES ? " — reintento " + (t + 1) + "/" + TRIES : ""));
        }
        throw new Failed(String.format("no se pudo escribir el sector %06X (%s)", addr, last), true);
    }

    /** Step 2: makes 0x4000..0x92FFF equal to img (and optionally 0xEA000.. to its bt.bin). Resumable. */
    public void repair(Image img, boolean writeBt, Progress p) throws Failed {
        try {
            Report r = new Report();
            identify(r);
            if (!r.problems.isEmpty()) throw new Failed("comprobación previa: " + String.join("; ", r.problems), false);
            if (img.chipKey != unitChipKey)
                throw new Failed(String.format("%s es para la clave %04X y el chip tiene %04X", img.name, img.chipKey, unitChipKey), false);
            log.log("Comprobación previa OK (clave, flash, cabecera" + (headVerified ? " V15" : " NO verificada") + "); escribiendo " + img.name);

            boolean[] differs = new boolean[NSEC];
            int nDiff = 0;
            for (int k = 0; k < NSEC; k++) {
                checkCancel();
                int a = Image.FW_START + k * Uboot.SECTOR;
                differs[k] = !Arrays.equals(u.readSector(a), want(img, a));
                if (differs[k]) nDiff++;
                p.progress("Leyendo", k + 1, NSEC);
            }
            sectorsSame = NSEC - nDiff;
            log.log("Sectores a escribir: " + nDiff + " (ya iguales: " + sectorsSame + ")");

            boolean mainOk = false;
            for (int pass = 1; pass <= 2 && !mainOk; pass++) {
                writeDiffering(img, differs, p);
                nDiff = 0;
                for (int k = 0; k < NSEC; k++) {
                    checkCancel();
                    int a = Image.FW_START + k * Uboot.SECTOR;
                    differs[k] = !Arrays.equals(u.readSector(a), want(img, a));
                    if (differs[k]) { nDiff++; log.log(String.format("⚠ relectura final: %06X distinto", a)); }
                    p.progress("Verificando todo", k + 1, NSEC);
                }
                mainOk = nDiff == 0;
                if (!mainOk) log.log("Relectura final: " + nDiff + " sectores distintos, pasada " + (pass + 1));
            }
            if (!mainOk) throw new Failed("la relectura final no coincide", true);
            log.log("Relectura final completa: 0x4000-0x92FFF = " + img.name + " ✓ (" + sectorsWritten + " sectores escritos, "
                    + verifyRetries + " reintentos)");
            if (writeBt && img.bt != null) writeBtSegment(img, p);
        } catch (Uboot.UsbError e) {
            throw new Failed("error USB: " + e.getMessage(), wroteSomething);
        }
    }

    /** The Bluetooth segment: [0xEA000, 0xEA000 + whole sectors of bt.bin), the last sector's tail 0xFF. */
    private void writeBtSegment(Image img, Progress p) throws Failed, Uboot.UsbError {
        int len = img.bt.length, n = (len + Uboot.SECTOR - 1) / Uboot.SECTOR;
        if (Image.BT_LO + n * Uboot.SECTOR > Image.BT_HI) throw new Failed("bt.bin no entra en 0xEA000-0xFBFFF", true);
        byte[][] w = new byte[n][];
        boolean[] differs = new boolean[n];
        boolean any = false;
        for (int k = 0; k < n; k++) {
            w[k] = new byte[Uboot.SECTOR];
            Arrays.fill(w[k], (byte) 0xFF);
            System.arraycopy(img.bt, k * Uboot.SECTOR, w[k], 0, Math.min(Uboot.SECTOR, len - k * Uboot.SECTOR));
            differs[k] = !Arrays.equals(u.readSector(Image.BT_LO + k * Uboot.SECTOR), w[k]);
            any |= differs[k];
        }
        if (any && !probed) probeErase(img);              // no erase outside the app area before the 4 KiB proof
        for (int k = 0; k < n; k++) {
            if (differs[k]) writeVerified(Image.BT_LO + k * Uboot.SECTOR, w[k], true);
            p.progress("Segmento Bluetooth", k + 1, n);
        }
        log.log(String.format("Segmento Bluetooth 0xEA000-0x%X = bt.bin ✓ (%d sectores escritos)", Image.BT_LO + n * Uboot.SECTOR - 1, btWritten));
    }

    /**
     * The 64 KiB block 0x40000.. right first, then 0x48000 erased and written again: the other 15 sectors of the
     * block must read back unchanged. Proves ERASE_SECTOR erases 4 KiB before anything near the head is erased.
     */
    private void probeErase(Image img) throws Failed, Uboot.UsbError {
        for (int a = PROBE_BLOCK; a < PROBE_BLOCK + 0x10000; a += Uboot.SECTOR) {
            if (blank(want(img, a))) throw new Failed(String.format("%s: el bloque de prueba %06X está vacío en el paquete", img.name, a), wroteSomething);
            if (!Arrays.equals(u.readSector(a), want(img, a))) writeVerified(a, want(img, a), false);
        }
        for (int a = PROBE_BLOCK; a < PROBE_BLOCK + 0x10000; a += Uboot.SECTOR) {
            if (!Arrays.equals(u.readSector(a), want(img, a)))
                throw new Failed(String.format("bloque de prueba %06X no quedó bien antes de la prueba (¿el borrado NO es de 4 KiB?)."
                        + " Se detuvo lejos de la cabecera; no sigas y mandá el registro.", a), true);
        }
        writeVerified(PROBE_SECTOR, want(img, PROBE_SECTOR), false);
        for (int a = PROBE_BLOCK; a < PROBE_BLOCK + 0x10000; a += Uboot.SECTOR) {
            if (!Arrays.equals(u.readSector(a), want(img, a)))
                throw new Failed(String.format("el borrado de 0x%X también cambió 0x%X: el borrado NO es de 4 KiB."
                        + " Se detuvo lejos de la cabecera; no sigas y mandá el registro.", PROBE_SECTOR, a), true);
        }
        probed = true;
        log.log("Prueba de borrado: 4 KiB exactos ✓ (bloque 0x40000-0x4FFFF intacto)");
    }

    private void writeDiffering(Image img, boolean[] differs, Progress p) throws Failed, Uboot.UsbError {
        int total = 0;
        for (boolean b : differs) if (b) total++;
        if (total == 0) return;
        int done = 0;
        probeErase(img);                                  // 1. the probe block, then the 4 KiB proof
        for (int a = PROBE_BLOCK; a < PROBE_BLOCK + 0x10000; a += Uboot.SECTOR) {
            int k = (a - Image.FW_START) / Uboot.SECTOR;
            if (differs[k]) { differs[k] = false; p.progress("Escribiendo", ++done, total); }
        }
        int rest = 0;                                     // 2. 0x4000 (the app's directory) erased first, written last
        for (int k = 1; k < NSEC; k++) if (differs[k]) rest++;
        if (rest > 0) {
            wroteSomething = true;
            eraseOrder.add(Image.FW_START);
            u.eraseSector(Image.FW_START);
            differs[0] = true;
            log.log("0x4000 (directorio de la app) borrado: se escribe al final");
            total = done + rest + 1;
        }
        for (int k = 1; k < NSEC; k++) {
            if (!differs[k]) continue;
            int a = Image.FW_START + k * Uboot.SECTOR;
            writeVerified(a, want(img, a), false);
            differs[k] = false;
            p.progress("Escribiendo", ++done, total);
            if (done % 16 == 1) log.log(String.format("Escrito %06X (%d de %d)", a, done, total));
        }
        if (differs[0]) {
            writeVerified(Image.FW_START, want(img, Image.FW_START), false);
            differs[0] = false;
            p.progress("Escribiendo", ++done, total);
            log.log("0x4000 escrito al final ✓");
        }
    }
}
