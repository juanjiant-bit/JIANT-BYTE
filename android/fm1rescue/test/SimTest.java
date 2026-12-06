// SPDX-License-Identifier: GPL-3.0-only
// Computer-side test of the app's protocol code (no Android, no phone) against a simulated FM-1
// in its boot mode: a fake USB transport that speaks Bulk-Only Transport (CBW/CSW) and the
// JieLi vendor commands of the mask ROM (UBOOT1.00) and of wl82loader (LoaderV2), backed by a
// 1 MiB NOR flash (erase -> 0xFF, program only clears bits).
//
//   test/run.sh     (builds this, the C reference from the RP2040 rescue code, and runs both)
import fm.jiant.rescue.Catalog;
import fm.jiant.rescue.Image;
import fm.jiant.rescue.Rescue;
import fm.jiant.rescue.Uboot;

import java.nio.file.Files;
import java.nio.file.Path;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.HashSet;
import java.util.List;
import java.util.Random;
import java.util.Set;

public class SimTest {
    static int failures, checks;

    static void check(boolean ok, String what) {
        checks++;
        if (!ok) { failures++; System.out.println("  FAIL: " + what); }
    }

    // ------------------------------------------------------------------ the simulated FM-1

    static class FakeFm1 implements Uboot.Transport {
        final byte[] flash;
        byte[] loaderRef;
        final byte[] ram = new byte[0x8000];             // 0x1C02000..
        boolean loader;                                  // LoaderV2 running (after JUMP)
        int chipKey = 0x980F, flashId = 0x856014, buffSize = 0x1000, eraseSize = 0x1000;
        String product = "UBOOT1.00";
        // faults
        int dieAfterPrograms = -1;                       // the link drops after this many WRITE_FLASH
        Set<Integer> badOnce = new HashSet<>();          // sector: its first program flips a bit
        int badAlways = -1;                              // sector: every program flips a bit
        boolean stallCswOnce;
        long idleResetMs = -1;                           // the loader resets the chip after this long without a command
        long lastCmdNs = System.nanoTime();
        // records
        int programs, protocolErrors, clearHalts, resets;
        final List<Integer> erases = new ArrayList<>();
        final List<Integer> programAddrs = new ArrayList<>();
        boolean dead;
        // BOT state
        private int stage;                               // 0 CBW, 1 data out, 2 data in, 3 CSW
        private byte[] cbw, inData, outData;
        private int inPos, outLen, status;

        FakeFm1(byte[] flash, byte[] loaderRef) { this.flash = flash; this.loaderRef = loaderRef; }

        static int le32(byte[] p, int o) {
            return (p[o] & 0xFF) | (p[o + 1] & 0xFF) << 8 | (p[o + 2] & 0xFF) << 16 | (p[o + 3] & 0xFF) << 24;
        }

        public int maxPacketIn() { return 512; }
        public boolean clearHalt(boolean in) { clearHalts++; return !dead; }
        public boolean massStorageReset() { resets++; stage = 0; return !dead; }
        public boolean resetToggles() { return !dead; }
        int dropCbws;                                    // CBWs silently swallowed (toggle mismatch)
        byte[] stale;                                    // bytes pending on IN before the first command

        public int bulkOut(byte[] buf, int len, int to) {
            if (dead) return -1;
            if (stage == 0 && dropCbws > 0) { dropCbws--; return len; }
            if (stage == 0) {
                if (loader && idleResetMs > 0 && (System.nanoTime() - lastCmdNs) / 1000000 > idleResetMs) {
                    loader = false;                      // watchdog: the chip resets and leaves the bus
                    dead = true;
                    return -1;
                }
                lastCmdNs = System.nanoTime();
                if (len != 31 || le32(buf, 0) != 0x43425355) { protocolErrors++; return -1; }
                cbw = Arrays.copyOf(buf, 31);
                int dlen = le32(cbw, 8);
                boolean in = (cbw[12] & 0x80) != 0;
                if (cbw[13] != 0 || cbw[14] < 1 || cbw[14] > 16) protocolErrors++;
                if (dlen == 0) { execute(null); stage = 3; }
                else if (in) { execute(null); stage = 2; inPos = 0; }
                else { outData = new byte[dlen]; outLen = 0; stage = 1; }
                return len;
            }
            if (stage == 1) {
                int n = Math.min(len, outData.length - outLen);
                System.arraycopy(buf, 0, outData, outLen, n);
                outLen += n;
                if (outLen == outData.length) { execute(outData); stage = 3; }
                return len;
            }
            protocolErrors++;
            return -1;
        }

        public int bulkIn(byte[] buf, int off, int len, int to) {
            if (dead) return -1;
            if (stale != null) { int n = Math.min(len, stale.length); System.arraycopy(stale, 0, buf, off, n); stale = null; return n; }
            if (stage == 2) {
                int n = Math.min(len, inData.length - inPos);
                System.arraycopy(inData, inPos, buf, off, n);
                inPos += n;
                if (inPos == inData.length) stage = 3;
                return n;
            }
            if (stage == 3) {
                if (stallCswOnce) { stallCswOnce = false; return -1; }
                if (len < 13) { protocolErrors++; return -1; }
                byte[] csw = new byte[13];
                int[] w = {0x53425355, le32(cbw, 4), 0};
                for (int i = 0; i < 3; i++) for (int b = 0; b < 4; b++) csw[i * 4 + b] = (byte) (w[i] >> (8 * b));
                csw[12] = (byte) status;
                System.arraycopy(csw, 0, buf, off, 13);
                stage = 0;
                return 13;
            }
            return -1;                                   // nothing to send: the device NAKs, the host times out
        }

        private int arg32(int o) {
            return (cbw[15 + o] & 0xFF) << 24 | (cbw[16 + o] & 0xFF) << 16 | (cbw[17 + o] & 0xFF) << 8 | (cbw[18 + o] & 0xFF);
        }

        private byte[] echo(int cmd) {
            byte[] r = new byte[16];
            r[0] = (byte) (cmd >> 8);
            r[1] = (byte) cmd;
            return r;
        }

        /** Runs the command once its data (if any) is in. Sets inData for an IN stage and status for the CSW. */
        private void execute(byte[] data) {
            byte[] cdb = Arrays.copyOfRange(cbw, 15, 15 + cbw[14]);
            int dlen = le32(cbw, 8);
            boolean in = (cbw[12] & 0x80) != 0;
            status = 0;
            inData = new byte[dlen];
            if (cdb[0] == 0 && cbw[14] == 6 && dlen == 0) return;   // TEST UNIT READY: good status
            if ((cdb[0] & 0xFF) == 0x12) {                       // INQUIRY
                if (!in || dlen != 36) { status = 1; protocolErrors++; return; }
                byte[] r = new byte[36];
                r[0] = 0; r[1] = (byte) 0x80; r[4] = 31;
                byte[] v = String.format("%-8s%-16s%-4s", "JIELI", product, "1.00").getBytes();
                System.arraycopy(v, 0, r, 8, 28);
                inData = r;
                return;
            }
            if (cbw[14] != 16) { status = 1; protocolErrors++; return; }
            int cmd = (cdb[0] & 0xFF) << 8 | (cdb[1] & 0xFF);
            int addr = arg32(2);
            int n = (cdb[6] & 0xFF) << 8 | (cdb[7] & 0xFF);
            if (!loader) {                                        // mask ROM UBOOT1.00
                if (cmd == 0xFB06 && !in && dlen == n && n <= 512 && pad(cdb, 11)) {
                    int crc = (cdb[9] & 0xFF) | (cdb[10] & 0xFF) << 8;
                    if (cdb[8] != 0 || crc != Uboot.crc16(data, 0, n, 0) || addr < 0x1C02000 || addr + n > 0x1C02000 + ram.length) {
                        status = 1; protocolErrors++; return;
                    }
                    System.arraycopy(data, 0, ram, addr - 0x1C02000, n);
                    return;
                }
                if (cmd == 0xFB08 && in && dlen == 16 && pad(cdb, 8)) {
                    int arg = (cdb[6] & 0xFF) << 8 | (cdb[7] & 0xFF);
                    if (addr != 0x1C02000 || arg != 1 || !Arrays.equals(Arrays.copyOf(ram, loaderRef.length), loaderRef)) {
                        status = 1; protocolErrors++; return;
                    }
                    inData = echo(cmd);
                    loader = true;
                    return;
                }
                status = 1;                                       // anything else: not in the ROM
                protocolErrors++;
                return;
            }
            switch (cmd) {                                        // LoaderV2
                case 0xFC14:
                    if (!in || dlen != 16 || !pad(cdb, 2)) break;
                    inData = echo(cmd);
                    inData[2] = (byte) (buffSize >> 24); inData[3] = (byte) (buffSize >> 16);
                    inData[4] = (byte) (buffSize >> 8); inData[5] = (byte) buffSize;
                    return;
                case 0xFC09: {
                    if (!in || dlen != 16 || addr != 0x00AC6900 || !pad(cdb, 6)) break;
                    inData = echo(cmd);
                    byte[] k = {(byte) chipKey, (byte) (chipKey >> 8)};
                    Uboot.crcCipher(k, 0, 2);
                    inData[2 + 5] = k[0];
                    inData[2 + 4] = k[1];
                    return;
                }
                case 0xFC0A:
                    if (!in || dlen != 16 || !pad(cdb, 2)) break;
                    inData = echo(cmd);
                    inData[2] = 3;
                    inData[4] = (byte) flashId; inData[5] = (byte) (flashId >> 8); inData[6] = (byte) (flashId >> 16);
                    return;
                case 0xFD05:
                    if (!in || dlen != n || n == 0 || n > buffSize || addr + n > flash.length || !pad(cdb, 8)) break;
                    inData = Arrays.copyOfRange(flash, addr, addr + n);
                    return;
                case 0xFB01: {
                    if (!in || dlen != 16 || !pad(cdb, 6)) break;
                    int base = addr & ~(eraseSize - 1);
                    erases.add(addr);
                    Arrays.fill(flash, base, base + eraseSize, (byte) 0xFF);
                    inData = echo(cmd);
                    return;
                }
                case 0xFB04: {
                    if (in || dlen != n || n != 512 || cdb[8] != 0 || !pad(cdb, 11)) break;
                    int crc = (cdb[9] & 0xFF) | (cdb[10] & 0xFF) << 8;
                    if (crc != Uboot.crc16(data, 0, n, 0)) break;
                    programs++;
                    programAddrs.add(addr);
                    int sec = addr & ~0xFFF;
                    for (int i = 0; i < n; i++) flash[addr + i] &= data[i];
                    if ((addr & 0xFFF) == 0x200 && (badOnce.remove(sec) || sec == badAlways)) flash[addr + 17] ^= 0x01;
                    if (dieAfterPrograms >= 0 && programs >= dieAfterPrograms) dead = true;
                    return;
                }
                default:
            }
            status = 1;
            protocolErrors++;
        }

        private static boolean pad(byte[] cdb, int from) {
            for (int i = from; i < 16; i++) if (cdb[i] != (byte) 0xFF) return false;
            return true;
        }
    }

    // ------------------------------------------------------------------ helpers

    static Image byteImg, fmImg;
    static byte[] loader, v15Head, v16Head, otherArea;

    /** A unit: a head, the firmware area some other firmware left (20 sectors corrupted), random data above. */
    static byte[] makeUnit(long seed, byte[] head) {
        byte[] f = new byte[Uboot.FLASH_SIZE];
        new Random(seed).nextBytes(f);
        System.arraycopy(head, 0, f, 0, 0x4000);
        if (otherArea != null) System.arraycopy(otherArea, 0, f, 0x4000, Image.FW_LEN);
        Random r = new Random(seed ^ 0x55);
        for (int i = 0; i < 20; i++) {
            int a = 0x4000 + r.nextInt(Image.FW_LEN / 4096) * 4096;
            for (int k = 0; k < 4096; k += 7) f[a + k] ^= (byte) (k * 31 + i);
        }
        return f;
    }

    static byte[] makeUnit(long seed) { return makeUnit(seed, v15Head); }

    static boolean same(byte[] a, byte[] b, int lo, int hi) {
        return Arrays.equals(Arrays.copyOfRange(a, lo, hi), Arrays.copyOfRange(b, lo, hi));
    }

    static boolean outsideSame(byte[] a, byte[] b) {
        return same(a, b, 0, 0x4000) && same(a, b, 0x93000, a.length);
    }

    static boolean areaIs(byte[] f, Image img) {
        return Arrays.equals(Arrays.copyOfRange(f, 0x4000, 0x93000), img.region);
    }

    static final StringBuilder LOG = new StringBuilder();
    static final Uboot.Log L = s -> LOG.append(s).append('\n');
    static final Rescue.Progress P = (ph, d, t) -> { };
    static List<Image> both() { return List.of(byteImg, fmImg); }

    static Rescue session(FakeFm1 fm) { return new Rescue(new Uboot(fm, L), loader, L); }

    static boolean erasesInRange(FakeFm1 fm, boolean btAllowed) {
        for (int a : fm.erases) if (!Uboot.writable(a) && !(btAllowed && Uboot.btWritable(a))) return false;
        for (int a : fm.programAddrs) {
            boolean main = a >= 0x4000 && a + 512 <= 0x93000, bt = btAllowed && a >= 0xEA000 && a + 512 <= 0xFC000;
            if ((!main && !bt) || (a & 511) != 0) return false;
        }
        return true;
    }

    /** The write-order rules: first erase in the probe block, nothing in 0x4000..0xFFFF before the 4 KiB proof,
     *  0x4000 erased before the other sectors and programmed last (of the main area). */
    static void checkOrder(FakeFm1 fm, String what) {
        int first = fm.erases.get(0);
        check(first >= 0x40000 && first < 0x50000, what + String.format(": first erase in the probe block (%X)", first));
        int probe = fm.erases.indexOf(0x48000);
        for (int k = 0; k < probe; k++) check(fm.erases.get(k) >= 0x10000, what + ": nothing near the head before the proof");
        int i4000 = fm.erases.indexOf(0x4000), firstOther = -1;
        for (int k = 0; k < fm.erases.size(); k++) { int a = fm.erases.get(k); if ((a < 0x40000 || a >= 0x50000) && a != 0x4000 && a < 0x93000) { firstOther = k; break; } }
        check(i4000 >= 0 && (firstOther < 0 || i4000 < firstOther), what + ": 0x4000 erased before the rest");
        int lastMain = -1;
        for (int k = 0; k < fm.programAddrs.size(); k++) if (fm.programAddrs.get(k) < 0x93000) lastMain = k;
        check(fm.programAddrs.get(lastMain - 7) == 0x4000, what + ": 0x4000 programmed last");
    }

    static final class MockNet implements Catalog.Fetcher {
        final java.util.Map<String, byte[]> files = new java.util.HashMap<>();
        final List<String> asked = new ArrayList<>();
        public byte[] get(String url) throws java.io.IOException {
            asked.add(url);
            byte[] b = files.get(url);
            if (b == null) throw new java.io.IOException("HTTP 404");
            return b.clone();
        }
    }

    public static void main(String[] args) throws Exception {
        Path assets = Path.of(args[1]);
        loader = Files.readAllBytes(assets.resolve(Image.LOADER_ASSET));
        byte[] bytePkg = Files.readAllBytes(assets.resolve(Image.EMBEDDED[0][0])), fmPkg = Files.readAllBytes(assets.resolve(Image.EMBEDDED[1][0]));
        byteImg = Image.load(bytePkg, Image.EMBEDDED[0][1], "integrado", Image.EMBEDDED[0][2]);
        fmImg = Image.load(fmPkg, Image.EMBEDDED[1][1], "integrado", Image.EMBEDDED[1][2]);
        if (args[0].equals("--sector")) {             // run.sh: the sector the C reference writes
            Files.write(Path.of(args[2]), Arrays.copyOfRange(byteImg.region, 0x48000 - 0x4000, 0x49000 - 0x4000));
            return;
        }
        String cRef = Files.readString(Path.of(args[2]));
        if (args.length > 3) otherArea = Arrays.copyOfRange(Image.parse(Files.readAllBytes(Path.of(args[3]))).flash, 0x4000, 0x93000);
        Image.checkLoader(loader);

        System.out.println("0. the embedded packages");
        v15Head = Arrays.copyOf(Image.parse(bytePkg).flash, 0x4000);
        check(Image.sha256(v15Head).equals(Image.V15_HEAD_SHA256), "the packages' head is M-VAVE's V15 head");
        check(Arrays.equals(v15Head, Arrays.copyOf(Image.parse(fmPkg).flash, 0x4000)), "FM's package carries the same head");
        // a stand-in for a V16 head (no V16 head is in the repositories): V15's with uboot.boot's code changed, its
        // entry list intact. Structurally valid, not M-VAVE's V15 head -> "not verified".
        v16Head = v15Head.clone();
        for (int i = 0x200; i < 0x210; i++) v16Head[i] ^= 0x5A;
        check(Image.parseHead(v16Head).ok, "the V16 stand-in head parses");
        check(byteImg.regionSha256.equals("47dba29901e04bb18e3f158cb1271f2cbb77e251b9c77690af7dbabe7ef1d316"), "BYTE v1.2.1 region sha256");
        check(fmImg.regionSha256.equals("ea8ab624059a4f4e89edbd054614e9aee6b4c8a37deef2be55e249692a5b55c5"), "FM V10.8.82 region sha256");
        check(byteImg.chipKey == 0x980F && fmImg.chipKey == 0x980F, "both packages for chip key 980F");
        check(byteImg.bt != null && !byteImg.hasC2, "BYTE v1.2.1: bt.bin, no c2.bin");
        check(fmImg.bt != null && fmImg.hasC2, "FM V10.8.82: bt.bin and c2.bin");
        for (Image im : both())
            for (int a = 0x40000; a < 0x50000; a += 4096) {
                boolean blank = true;
                for (int i = 0; i < 4096; i++) if (im.region[a - 0x4000 + i] != (byte) 0xFF) { blank = false; break; }
                check(!blank, im.name + String.format(": probe block sector %X not blank", a));
            }
        byte[] bad = bytePkg.clone();
        bad[100000] ^= 1;
        try { Image.load(bad, "x", "t", null); check(false, "a damaged package (no hash) must be refused by its CRC"); } catch (Image.Refused e) { check(true, ""); }
        try { Image.load(bytePkg, "x", "t", Image.EMBEDDED[1][2]); check(false, "wrong sha256 must be refused"); } catch (Image.Refused e) { check(true, ""); }
        if (args.length > 3) {
            try { Image.load(Files.readAllBytes(Path.of(args[3])), "v1.4.1", "t", null); check(false, "BYTE v1.4.1 must be refused"); }
            catch (Image.Refused e) { check(e.getMessage().contains("retirada"), "v1.4.1 refused as withdrawn: " + e.getMessage()); }
        }
        if (otherArea != null) System.out.println("   (firmware area of the simulated units: " + args[3] + "'s, 20 sectors corrupted)");

        System.out.println("1. CDBs byte for byte against the RP2040 C code (jieli_uboot.c)");
        {
            byte[] f = new byte[Uboot.FLASH_SIZE];
            Arrays.fill(f, (byte) 0x5A);
            FakeFm1 fm = new FakeFm1(f, loader);
            Uboot u = new Uboot(fm, L);
            u.transcript = new StringBuilder();
            u.ensureLoader(loader);
            Uboot.Info i = u.info();
            check(i.chipKey == 0x980F && i.flashId == 0x856014 && i.devType == 3, "info decoded");
            byte[] b = new byte[u.readChunk()];
            u.flashRead(0, u.readChunk(), b, 0);
            byte[] sec = Arrays.copyOfRange(byteImg.region, 0x48000 - 0x4000, 0x49000 - 0x4000);
            u.eraseSector(0x48000);
            u.programSector(0x48000, sec);
            for (int off = 0; off < 4096; off += 512) u.flashRead(0x48000 + off, 512, b, 0);
            check(Arrays.equals(Arrays.copyOfRange(f, 0x48000, 0x49000), sec), "sector written");
            for (int a : new int[] {0, 0x3000, 0x3FFF, 0x4001, 0x93000, 0xEA000, -4096}) {
                try { u.eraseSector(a); check(false, "erase " + a + " must be refused"); } catch (IllegalArgumentException e) { check(true, ""); }
                try { u.programSector(a, sec); check(false, "program " + a + " must be refused"); } catch (IllegalArgumentException e) { check(true, ""); }
            }
            for (int a : new int[] {0, 0x4000, 0x93000, 0xE9000, 0xFC000, 0xFF000, 0xEA001}) {
                try { u.eraseBtSector(a); check(false, "BT erase " + a + " must be refused"); } catch (IllegalArgumentException e) { check(true, ""); }
                try { u.programBtSector(a, sec); check(false, "BT program " + a + " must be refused"); } catch (IllegalArgumentException e) { check(true, ""); }
            }
            check(u.transcript.toString().equals(cRef), "Java CDB transcript differs from the C one");
            System.out.println("   " + u.transcript.toString().split("\n").length + " commands identical to the C code's");
            check(fm.protocolErrors == 0, "protocol errors " + fm.protocolErrors);
        }

        System.out.println("2. head V15 / V16 (stand-in) x firmware BYTE / FM: diagnosis, then repair");
        int combo = 0;
        for (byte[] head : new byte[][] {v15Head, v16Head})
            for (Image img : both()) {
                String what = (head == v15Head ? "V15 head" : "V16 stand-in head") + " + " + img.name;
                byte[] f = makeUnit(100 + combo++, head), before = f.clone();
                FakeFm1 fm = new FakeFm1(f, loader);
                if (head == v16Head) fm.flashId = 0xB36014;
                Rescue r = session(fm);
                Rescue.Report rep = r.diagnose(both(), P);
                check(rep.ok, what + ": diagnosis ok " + rep.problems);
                check(rep.offer.size() == 2, what + ": both firmwares offered");
                check(r.headVerified == (head == v15Head), what + ": head verified flag");
                check(Arrays.equals(f, before) && fm.erases.isEmpty() && fm.programs == 0, what + ": diagnosis wrote nothing");
                r.repair(img, false, P);
                check(areaIs(f, img), what + ": area == package");
                check(outsideSame(f, before), what + ": head, data and 0xEA000 unchanged byte for byte");
                check(erasesInRange(fm, false), what + ": every erase/program inside 0x4000..0x92FFF");
                check(fm.protocolErrors == 0, what + ": protocol errors");
                checkOrder(fm, what);
                System.out.println("   " + what + ": ok, " + r.sectorsWritten + " written, head "
                        + (r.headVerified ? "verified" : "NOT verified (flagged)"));
                if (combo == 1) for (String s : rep.lines) System.out.println("   | " + s);
            }
        {   // switching firmware: FM over BYTE, then BYTE again
            byte[] f = makeUnit(150), before = f.clone();
            session(new FakeFm1(f, loader)).repair(byteImg, false, P);
            session(new FakeFm1(f, loader)).repair(fmImg, false, P);
            check(areaIs(f, fmImg) && outsideSame(f, before), "BYTE -> FM");
            session(new FakeFm1(f, loader)).repair(byteImg, false, P);
            check(areaIs(f, byteImg) && outsideSame(f, before), "FM -> BYTE");
        }

        System.out.println("3. link lost mid-write, then resume (Reparar again)");
        {
            byte[] f = makeUnit(2), before = f.clone();
            FakeFm1 fm = new FakeFm1(f, loader);
            fm.dieAfterPrograms = 400;
            Rescue r = session(fm);
            r.diagnose(both(), P);
            boolean failed = false;
            try { r.repair(fmImg, false, P); } catch (Rescue.Failed e) { failed = true; System.out.println("   aborted: " + e.getMessage()); check(e.wroteSomething, "reports a partial write"); }
            check(failed, "the abort is reported");
            check(outsideSame(f, before) && !areaIs(f, fmImg), "after the abort: outside unchanged, area incomplete");
            boolean dirBlank = true;
            for (int i = 0x4000; i < 0x5000; i++) if (f[i] != (byte) 0xFF) dirBlank = false;
            check(dirBlank, "after the abort: 0x4000 (the app directory) is erased");
            FakeFm1 fm2 = new FakeFm1(f, loader);
            Rescue r2 = session(fm2);
            check(r2.diagnose(both(), P).ok, "diagnosis after the abort");
            r2.repair(fmImg, false, P);
            check(areaIs(f, fmImg) && outsideSame(f, before), "resumed: area == FM, outside unchanged");
            check(erasesInRange(fm, false) && erasesInRange(fm2, false), "all erases in range");
            check(r2.sectorsSame > 40, "resume kept the sectors already written (" + r2.sectorsSame + ")");
        }

        System.out.println("4. a verify mismatch is retried and reported");
        {
            byte[] f = makeUnit(3), before = f.clone();
            FakeFm1 fm = new FakeFm1(f, loader);
            fm.badOnce.add(0x50000);
            fm.badOnce.add(0x4000);
            LOG.setLength(0);
            Rescue r = session(fm);
            r.repair(byteImg, false, P);
            check(areaIs(f, byteImg) && outsideSame(f, before), "repaired despite the bad writes");
            check(r.verifyRetries == 2, "2 retries reported (" + r.verifyRetries + ")");
            check(LOG.indexOf("verificación falló en 050000") >= 0 && LOG.indexOf("verificación falló en 004000") >= 0, "log names the sectors");
        }

        System.out.println("5. a sector that never verifies -> clear error, nothing outside touched");
        {
            byte[] f = makeUnit(4), before = f.clone();
            FakeFm1 fm = new FakeFm1(f, loader);
            fm.badAlways = 0x60000;
            try { session(fm).repair(byteImg, false, P); check(false, "must fail"); } catch (Rescue.Failed e) {
                check(e.getMessage().contains("060000"), "message names 0x60000: " + e.getMessage());
            }
            check(java.util.Collections.frequency(fm.erases, 0x60000) == Rescue.TRIES, "3 tries");
            check(outsideSame(f, before) && erasesInRange(fm, false), "outside unchanged");
        }

        System.out.println("6. refusals: chip key mismatch, flash, damaged head, not UBOOT -> nothing written");
        {
            String[] names = {"chip key 1234 (no package for it)", "flash EF4014", "damaged head", "not UBOOT"};
            for (int c = 0; c < names.length; c++) {
                byte[] f = makeUnit(5 + c);
                if (c == 2) f[40] ^= 0x10;
                byte[] before = f.clone();
                final int cc = c;
                java.util.function.Supplier<FakeFm1> mk = () -> {
                    FakeFm1 x = new FakeFm1(f, loader);
                    if (cc == 0) x.chipKey = 0x1234;
                    if (cc == 1) x.flashId = 0xEF4014;
                    if (cc == 3) x.product = "UDISK";
                    return x;
                };
                Rescue.Report rep = session(mk.get()).diagnose(both(), P);
                check(!rep.ok, names[c] + ": diagnosis must say no");
                if (c == 0) check(rep.offer.isEmpty(), "no package offered for chip key 1234");
                if (c == 2) check(String.join(" ", rep.problems).contains("RP2040"), "damaged head: points to the RP2040 / computer route");
                for (Image img : both()) {
                    try { session(mk.get()).repair(img, true, P); check(false, names[c] + ": repair must refuse"); }
                    catch (Rescue.Failed e) { check(!e.wroteSomething, names[c] + ": refused before writing"); }
                }
                check(Arrays.equals(f, before), names[c] + ": flash unchanged");
                System.out.println("   " + names[c] + ": " + rep.problems);
            }
        }

        System.out.println("7. a loader whose 'sector' erase is 64 KiB -> stopped far from the head");
        {
            byte[] f = makeUnit(10), before = f.clone();
            FakeFm1 fm = new FakeFm1(f, loader);
            fm.eraseSize = 0x10000;
            try { session(fm).repair(byteImg, true, P); check(false, "must stop"); } catch (Rescue.Failed e) { System.out.println("   " + e.getMessage()); }
            check(same(f, before, 0, 0x40000) && same(f, before, 0x50000, f.length), "only the probe block touched");
        }

        System.out.println("8. a stalled CSW; 512-byte loader buffer; unit already right");
        {
            byte[] f = makeUnit(11), before = f.clone();
            FakeFm1 fm = new FakeFm1(f, loader);
            fm.stallCswOnce = true;
            fm.buffSize = 512;
            session(fm).repair(fmImg, false, P);
            check(areaIs(f, fmImg) && outsideSame(f, before), "repaired");
            FakeFm1 fm2 = new FakeFm1(f, loader);
            Rescue r2 = session(fm2);
            check(r2.diagnose(both(), P).lines.stream().anyMatch(s -> s.contains("JIANT FM V10.8.82 (clave 980F ✓, 143/143")), "diagnosis: 143/143 for FM");
            r2.repair(fmImg, false, P);
            check(fm2.erases.isEmpty() && fm2.programs == 0, "an already-right unit is not written at all");
        }

        System.out.println("9. the loader's 3 s watchdog");
        {
            byte[] f = makeUnit(12), before = f.clone();
            FakeFm1 fm = new FakeFm1(f, loader);
            fm.idleResetMs = 3000;
            Rescue r = session(fm);
            check(r.diagnose(both(), P).ok, "diagnosis");
            Thread.sleep(3300);
            try { r.repair(byteImg, false, P); check(false, "must fail"); } catch (Rescue.Failed e) { check(!e.wroteSomething, "reset before writing"); }
            check(Arrays.equals(f, before), "flash unchanged after the watchdog reset");
            FakeFm1 fm2 = new FakeFm1(f, loader);
            fm2.idleResetMs = 3000;
            Uboot u2 = new Uboot(fm2, L);
            Rescue r2 = new Rescue(u2, loader, L);
            check(r2.diagnose(both(), P).ok, "diagnosis again");
            for (int k = 0; k < 4; k++) { Thread.sleep(1100); u2.keepalive(); }
            r2.repair(byteImg, false, P);
            check(areaIs(f, byteImg) && outsideSame(f, before) && !fm2.dead, "repaired with keep-alive");
        }

        System.out.println("10. first CBWs silently dropped + a stale CSW pending -> probe recovers");
        {
            byte[] f = makeUnit(13), before = f.clone();
            FakeFm1 fm = new FakeFm1(f, loader);
            fm.dropCbws = 3;
            fm.stale = new byte[13];
            LOG.setLength(0);
            Rescue.Report rep = session(fm).diagnose(both(), P);
            check(rep.ok, "diagnosis ok after dropped CBWs");
            check(Arrays.equals(f, before), "nothing written");
            check(LOG.indexOf("drenaje inicial: 13 bytes") >= 0, "stale bytes drained and logged");
            check(LOG.indexOf("TEST UNIT READY intento 4") >= 0 && LOG.indexOf("TEST UNIT READY intento 5") < 0, "TUR succeeded on attempt 4");
            FakeFm1 dead = new FakeFm1(f.clone(), loader);
            dead.dropCbws = 100;
            try { session(dead).diagnose(both(), P); check(false, "must fail"); } catch (Uboot.UsbError e) { check(true, ""); }
        }

        System.out.println("11. optional Bluetooth segment (FM and BYTE): 0xEA000.., tail 0xFF, verified; nothing else");
        for (Image img : both()) {
            byte[] f = makeUnit(14), before = f.clone();
            FakeFm1 fm = new FakeFm1(f, loader);
            Rescue r = session(fm);
            r.repair(img, true, P);
            int n = (img.bt.length + 4095) / 4096;
            byte[] want = new byte[n * 4096];
            Arrays.fill(want, (byte) 0xFF);
            System.arraycopy(img.bt, 0, want, 0, img.bt.length);
            check(areaIs(f, img), img.name + ": main area");
            check(Arrays.equals(Arrays.copyOfRange(f, 0xEA000, 0xEA000 + want.length), want), img.name + ": bt.bin at 0xEA000, tail 0xFF");
            check(same(f, before, 0, 0x4000) && same(f, before, 0x93000, 0xEA000) && same(f, before, 0xEA000 + want.length, f.length),
                    img.name + ": head, data, VM and globals unchanged (incl. 0xC8000.., c2 never written)");
            check(erasesInRange(fm, true), img.name + ": erases in main area or the Bluetooth window");
            check(r.btWritten == n, img.name + ": " + n + " Bluetooth sectors written");
            FakeFm1 fm2 = new FakeFm1(f, loader);
            session(fm2).repair(img, true, P);
            check(fm2.programs == 0, img.name + ": second run writes nothing");
            System.out.println("   " + img.name + ": " + n + " Bluetooth sectors, ok");
        }
        {   // the segment only after the 4 KiB proof, even with the main area already right
            byte[] f = makeUnit(15);
            session(new FakeFm1(f, loader)).repair(fmImg, false, P);
            FakeFm1 fm = new FakeFm1(f, loader);
            session(fm).repair(fmImg, true, P);
            int firstBt = -1;
            for (int k = 0; k < fm.erases.size(); k++) if (fm.erases.get(k) >= 0xEA000) { firstBt = k; break; }
            check(firstBt > fm.erases.indexOf(0x48000) && fm.erases.indexOf(0x48000) >= 0, "Bluetooth erases only after the 4 KiB proof");
        }

        System.out.println("12. download path (mocked network): versions.json of both installers");
        {
            MockNet net = new MockNet();
            String bs = Catalog.BYTE_SITE + "firmware/", fs = Catalog.FM_SITE + "firmware/";
            net.files.put(bs + "versions.json", ("[{\"version\": \"BYTE v1.2.1-b0cf443\", \"file\": \"JIANT-B1T3-v1.2.1-b0cf443.fwsc\", \"sha256\": \""
                    + Image.EMBEDDED[0][2] + "\", \"commit\": \"b0cf443\"},"
                    + "{\"version\": \"BYTE bad\", \"file\": \"bad.fwsc\", \"sha256\": \"" + "0".repeat(64) + "\"},"
                    + "{\"version\": \"BYTE nosha\", \"file\": \"nosha.fwsc\"},"
                    + "{\"version\": \"BYTE beta\", \"file\": \"beta.fwsc\", \"sha256\": \"" + "1".repeat(64) + "\", \"status\": \"beta\"},"
                    + "{\"version\": \"evil\", \"file\": \"../../x.fwsc\", \"sha256\": \"" + "2".repeat(64) + "\"}]").getBytes());
            net.files.put(bs + "JIANT-B1T3-v1.2.1-b0cf443.fwsc", bytePkg);
            net.files.put(bs + "bad.fwsc", bytePkg);
            net.files.put(fs + "versions.json", ("[{\"version\": \"V10.8.82\", \"file\": \"felucca-V10.8.82.fwsc\", \"product\": \"FM-1_909\"},"
                    + "{\"version\": \"V10.8.81\", \"file\": \"felucca-V10.8.81.fwsc\", \"product\": \"FM-1_909\"}]").getBytes());
            net.files.put(fs + "felucca-V10.8.82.fwsc", fmPkg);
            byte[] torn = fmPkg.clone();
            torn[300000] ^= 0x40;
            net.files.put(fs + "felucca-V10.8.81.fwsc", torn);
            LOG.setLength(0);
            List<Catalog.Entry> l = Catalog.list(net, L);
            check(l.size() == 4, "4 entries listed (BYTE ok, BYTE bad hash, FM x2); nosha/beta/path skipped: " + l.size());
            for (Catalog.Entry e : l) check(!e.url.contains(".."), "no path tricks");
            Image b = Catalog.fetch(net, l.get(0));
            check(b.hashPublished && b.regionSha256.equals(byteImg.regionSha256), "BYTE download: published sha256 checked");
            try { Catalog.fetch(net, l.get(1)); check(false, "BYTE with a wrong published sha must be refused"); }
            catch (Image.Refused e) { System.out.println("   refused: " + e.getMessage()); }
            Image fmd = Catalog.fetch(net, l.get(2));
            check(!fmd.hashPublished && fmd.regionSha256.equals(fmImg.regionSha256), "FM download: no hash published, CRCs checked");
            try { Catalog.fetch(net, l.get(3)); check(false, "a torn FM package must be refused"); }
            catch (Image.Refused e) { System.out.println("   refused: " + e.getMessage()); }
            try { Catalog.fetch(net, new Catalog.Entry("X", "y", "https://example.com/firmware/x.fwsc", null)); check(false, "other host"); }
            catch (Image.Refused e) { check(true, ""); }
            // the downloaded image goes through the same repair
            byte[] f = makeUnit(16), before = f.clone();
            Rescue r = session(new FakeFm1(f, loader));
            Rescue.Report rep = r.diagnose(List.of(fmd), P);
            check(rep.ok && rep.offer.contains(fmd), "downloaded FM offered (key 980F)");
            r.repair(fmd, false, P);
            check(areaIs(f, fmImg) && outsideSame(f, before), "downloaded FM written");
            MockNet off = new MockNet();
            off.files.put(fs + "versions.json", net.files.get(fs + "versions.json"));
            check(Catalog.list(off, L).size() == 2, "one site down: the other still listed");
        }

        System.out.println(failures == 0 ? "\nall " + checks + " checks passed" : "\n" + failures + " FAILURE(S) of " + checks);
        System.exit(failures == 0 ? 0 : 1);
    }
}
