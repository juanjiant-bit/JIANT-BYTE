// SPDX-License-Identifier: GPL-3.0-only
// FM-1 Rescue: the JieLi WL82 boot-mode protocol (mask ROM "UBOOT1.00", then
// JieLi's loader "LoaderV2") over USB Mass Storage Bulk-Only Transport.
//
// A line-by-line port of JIANT FM's RP2040 rescue (rescue/firmware/src/jieli_uboot.c
// and pio_host.c bot_cmd), itself after kagaimiq's jl-uboot-tool (jltech/uboot.py,
// cipher.py, crc.py; MIT). No Android classes here: test/ runs it on a computer
// against a simulated FM-1.
//
// Safety, enforced here whatever the caller asks:
//   - flash erase / write only for whole 4 KiB sectors inside [0x4000, 0x93000) (the app area), or, through
//     the separate *Bt* calls, inside the Bluetooth segment's window [0xEA000, 0xFC000);
//   - no block erase, chip erase or chip-key write command exists in this file;
//   - memory writes only while the mask ROM stage runs, only for the loader upload.
package fm.jiant.rescue;

import java.io.IOException;
import java.util.Arrays;

public final class Uboot {
    /** Raw bulk endpoints of the FM-1's mass-storage interface. */
    public interface Transport {
        /** Sends len bytes; returns the count sent or a negative value on error. */
        int bulkOut(byte[] buf, int len, int timeoutMs);
        /** Receives up to len bytes into buf at off; returns the count or a negative value on error. */
        int bulkIn(byte[] buf, int off, int len, int timeoutMs);
        /** Clears a halted endpoint (in = the IN endpoint); false if not possible. */
        boolean clearHalt(boolean in);
        /** Bulk-Only Mass Storage Reset (class request 0xFF); false if not possible. */
        boolean massStorageReset();
        /** Max packet size of the IN endpoint (64 full speed, 512 high speed). */
        int maxPacketIn();
        /** SET_INTERFACE on the mass-storage interface: resets the data toggles on BOTH sides (host and device). */
        boolean resetToggles();
    }

    public interface Log { void log(String s); }

    // jieli_uboot.h
    public static final int CHIP_KEY = 0x980F;
    public static final int FLASH_ID = 0x856014;
    public static final int FLASH_ID_ALT = 0xB36014;    // autorescue.c FLASH_ID_ALT (2026 units)
    public static final int FLASH_SIZE = 1024 * 1024;
    public static final int IO_SIZE = 512;
    public static final int READ_MAX = 4096;
    public static final int SECTOR = 0x1000;
    public static final int WRITE_MIN = 0x4000;
    public static final int WRITE_END = 0x93000;
    public static final int LOADER_SIZE = 24064;

    // jieli_uboot.c
    static final int LOADER_ADDR = 0x1C02000;
    static final int LOADER_ARG = 0x0001;
    // ROM UBOOT1.00
    static final int CMD_WRITE_MEMORY = 0xFB06;
    static final int CMD_JUMP = 0xFB08;
    // LoaderV2
    static final int CMD_ERASE_SECTOR = 0xFB01;
    static final int CMD_WRITE_FLASH = 0xFB04;
    static final int CMD_READ_FLASH = 0xFD05;
    static final int CMD_READ_KEY = 0xFC09;
    static final int CMD_GET_ONLINE_DEVICE = 0xFC0A;
    static final int CMD_GET_USB_BUFF_SIZE = 0xFC14;

    static final int CBW_SIG = 0x43425355, CSW_SIG = 0x53425355;
    static final int T_CMD = 5000, T_ERASE = 10000;

    private final Transport t;
    private final Log log;
    private int tag = 1;
    private boolean loaderRunning;
    private int readChunk = IO_SIZE;
    private volatile long lastCmdMs;
    private final byte[] resp = new byte[16];

    /** Every CDB sent, in order, when non-null (tests: compared with the RP2040 C code's). */
    public StringBuilder transcript;

    public Uboot(Transport t, Log log) {
        this.t = t;
        this.log = log;
    }

    public static final class UsbError extends IOException {
        public UsbError(String m) { super(m); }
    }

    // ---------------------------------------------------------------- CRC / cipher

    /** CRC-16/XMODEM (poly 0x1021, no reflection), caller-supplied init (jl_crc16). */
    public static int crc16(byte[] d, int off, int len, int crc) {
        for (int i = off; i < off + len; i++) {
            crc ^= (d[i] & 0xFF) << 8;
            for (int b = 0; b < 8; b++) crc = (crc & 0x8000) != 0 ? ((crc << 1) ^ 0x1021) & 0xFFFF : (crc << 1) & 0xFFFF;
        }
        return crc;
    }

    private static final byte[] MAGIC = {   // GB2312, jieli_uboot.c jl_crc_cipher
        (byte) 0xC3, (byte) 0xCF, (byte) 0xC0, (byte) 0xE8, (byte) 0xCE, (byte) 0xD2, (byte) 0xB0, (byte) 0xAE,
        (byte) 0xC4, (byte) 0xE3, (byte) 0xA3, (byte) 0xAC, (byte) 0xD3, (byte) 0xF1, (byte) 0xC1, (byte) 0xD6,
    };

    /** jl_crc_cipher with key 0xFFFFFFFF (an XOR stream: the same call ciphers and deciphers). */
    public static void crcCipher(byte[] buf, int off, int len) {
        int crc = crc16(new byte[] {(byte) 0xFF, (byte) 0xFF}, 0, 2, 0xFFFF);
        for (int i = 0; i < len; i++) {
            crc = crc16(MAGIC, i % 16, 1, crc);
            buf[off + i] ^= (byte) crc;
        }
    }

    // ---------------------------------------------------------------- Bulk-Only Transport

    private static void le32(byte[] p, int o, int v) {
        p[o] = (byte) v; p[o + 1] = (byte) (v >> 8); p[o + 2] = (byte) (v >> 16); p[o + 3] = (byte) (v >> 24);
    }

    private static int rd32le(byte[] p, int o) {
        return (p[o] & 0xFF) | (p[o + 1] & 0xFF) << 8 | (p[o + 2] & 0xFF) << 16 | (p[o + 3] & 0xFF) << 24;
    }

    static void be32(byte[] p, int o, int v) {
        p[o] = (byte) (v >> 24); p[o + 1] = (byte) (v >> 16); p[o + 2] = (byte) (v >> 8); p[o + 3] = (byte) v;
    }

    /** IN data: as many transfers as it takes, until len or a short packet. */
    private int readIn(byte[] buf, int len, int timeout) {
        int got = 0, mps = Math.max(1, t.maxPacketIn());
        while (got < len) {
            int n = t.bulkIn(buf, got, len - got, timeout);
            if (n < 0) return got == 0 ? -1 : got;
            got += n;
            if (n == 0 || n % mps != 0) break;          // short packet: end of the data stage
        }
        return got;
    }

    private boolean readCsw(byte[] csw, int timeout) {
        int n = t.bulkIn(csw, 0, 13, timeout);
        if (n == 13) return true;
        // BOT 6.7.2: a STALL on the CSW read -> clear it, try once more
        t.clearHalt(true);
        return t.bulkIn(csw, 0, 13, timeout) == 13;
    }

    private void recover() {
        // BOT 5.3.4 reset recovery: Mass Storage Reset, then clear both endpoints
        t.massStorageReset();
        t.clearHalt(true);
        t.clearHalt(false);
    }

    /**
     * One Bulk-Only command (pio_host.c bot_cmd). len == 0: no data stage. Returns the IN byte count
     * (or len for OUT). Throws on any transport error, bad CSW or CSW status != 0.
     */
    int bot(byte[] cdb, boolean in, byte[] buf, int len, int timeout) throws UsbError {
        byte[] cbw = new byte[31];
        int myTag = tag++;
        le32(cbw, 0, CBW_SIG);
        le32(cbw, 4, myTag);
        le32(cbw, 8, len);
        cbw[12] = (byte) (in ? 0x80 : 0x00);
        cbw[13] = 0;                                     // LUN 0
        cbw[14] = (byte) cdb.length;
        System.arraycopy(cdb, 0, cbw, 15, cdb.length);
        if (transcript != null) {
            transcript.append("CDB ").append(hex(cdb, 0, cdb.length)).append(in ? " IN " : " OUT ").append(len);
            if (!in && len > 0) transcript.append(" data-crc16 ").append(String.format("%04X", crc16(buf, 0, len, 0)));
            transcript.append('\n');
        }
        lastCmdMs = System.currentTimeMillis();
        if (t.bulkOut(cbw, 31, Math.min(timeout, T_CMD)) != 31) {
            recover();
            throw new UsbError("CBW no aceptado");
        }
        int got = 0;
        if (len > 0) {
            if (in) {
                got = readIn(buf, len, timeout);
                if (got < 0) {
                    t.clearHalt(true);                   // BOT 6.7.2: a stalled data stage, then the CSW
                    got = 0;
                }
            } else {
                int n = t.bulkOut(buf, len, timeout);
                if (n != len) {
                    recover();
                    throw new UsbError("envío de datos falló (" + n + "/" + len + ")");
                }
                got = len;
            }
        }
        byte[] csw = new byte[13];
        if (!readCsw(csw, timeout)) {
            recover();
            throw new UsbError("sin CSW");
        }
        if (rd32le(csw, 0) != CSW_SIG || rd32le(csw, 4) != myTag) {
            recover();
            throw new UsbError(String.format("CSW inválido sig=%08X tag=%d", rd32le(csw, 0), rd32le(csw, 4)));
        }
        if (csw[12] != 0) throw new UsbError("CSW estado " + (csw[12] & 0xFF) + " residuo " + rd32le(csw, 8));
        lastCmdMs = System.currentTimeMillis();
        return got;
    }

    // ---------------------------------------------------------------- JieLi commands

    /** CDB = cmd (u16 BE) + args, padded with 0xFF to 16 bytes (make_cdb). */
    static byte[] cdb(int cmd, byte[] args, int nargs) {
        byte[] c = new byte[16];
        Arrays.fill(c, (byte) 0xFF);
        c[0] = (byte) (cmd >> 8);
        c[1] = (byte) cmd;
        if (nargs > 0) System.arraycopy(args, 0, c, 2, nargs);
        return c;
    }

    /** cmd_exec: 16-byte data-IN, resp[0..1] echoes the command. */
    private void exec(int cmd, byte[] args, int nargs, int timeout) throws UsbError {
        Arrays.fill(resp, (byte) 0);
        bot(cdb(cmd, args, nargs), true, resp, 16, timeout);
        int echo = (resp[0] & 0xFF) << 8 | (resp[1] & 0xFF);
        if (echo != cmd) throw new UsbError(String.format("orden %04X respondida como %04X", cmd, echo));
    }

    /** Reads and logs whatever is pending on bulk IN (a stale CSW or data left by another driver). */
    private void drain(String when) {
        byte[] b = new byte[512];
        for (int i = 0; i < 8; i++) {
            int n = t.bulkIn(b, 0, 512, 200);
            if (n <= 0) { if (i == 0) log.log("drenaje " + when + ": nada pendiente (" + n + ")"); return; }
            log.log("drenaje " + when + ": " + n + " bytes pendientes: " + hex(b, 0, Math.min(n, 64)));
        }
    }

    private void fullRecovery(String why) {
        boolean r = t.massStorageReset(), hi = t.clearHalt(true), ho = t.clearHalt(false), si = t.resetToggles();
        log.log("recuperación (" + why + "): MS reset " + r + ", clear halt IN " + hi + " OUT " + ho + ", SET_INTERFACE " + si);
    }

    /**
     * Before the first vendor command (read only): drain bulk IN, reset recovery plus a toggle reset, drain again,
     * then TEST UNIT READY (no data stage) with short timeouts until any valid CSW comes back (any status: the link
     * works). Each attempt re-sends the CBW (a CBW lost to a toggle mismatch is taken on the next send) and reads
     * the CSW once more after a failure.
     */
    public void probe() throws UsbError {
        drain("inicial");
        fullRecovery("antes del primer comando");
        drain("tras la recuperación");
        byte[] tur = new byte[6];
        for (int a = 1; a <= 6; a++) {
            byte[] cbw = new byte[31];
            int myTag = tag++;
            le32(cbw, 0, CBW_SIG);
            le32(cbw, 4, myTag);
            cbw[14] = 6;
            int n = t.bulkOut(cbw, 31, 1500);
            byte[] csw = new byte[13];
            int c1 = n == 31 ? t.bulkIn(csw, 0, 13, 1500) : -99, c2 = -99;
            if (c1 != 13 && n == 31) c2 = t.bulkIn(csw, 0, 13, 1500);
            boolean ok = (c1 == 13 || c2 == 13) && rd32le(csw, 0) == CSW_SIG;
            log.log("TEST UNIT READY intento " + a + ": CBW " + n + ", CSW " + c1 + "/" + c2
                    + (ok ? String.format(", tag %d (esperado %d), estado %d", rd32le(csw, 4), myTag, csw[12]) : ""));
            if (ok && rd32le(csw, 4) == myTag) return;
            if (ok) continue;                               // an older CSW: read on, the next one is ours
            if (a % 2 == 1) fullRecovery("intento " + a); else { t.clearHalt(true); t.clearHalt(false); }
            drain("intento " + a);
        }
        throw new UsbError("el FM-1 no contesta comandos USB (sin CSW tras 6 intentos)");
    }

    /** SCSI INQUIRY (pio_host.c probe_inquiry): {vendor, product, revision}. */
    public String[] inquiry() throws UsbError {
        byte[] d = new byte[36];
        int got = -1;
        UsbError last = null;
        for (int a = 1; a <= 4 && got < 0; a++) {
            try { got = bot(new byte[] {0x12, 0, 0, 0, 36, 0}, true, d, 36, 2000); }
            catch (UsbError e) { last = e; log.log("INQUIRY intento " + a + ": " + e.getMessage()); }
        }
        if (got < 0) throw last;
        if (got < 36) throw new UsbError("INQUIRY corto (" + got + " bytes)");
        return new String[] {ascii(d, 8, 8), ascii(d, 16, 16), ascii(d, 32, 4)};
    }

    private static String ascii(byte[] d, int o, int n) {
        StringBuilder s = new StringBuilder();
        for (int i = o; i < o + n; i++) {
            int c = d[i] & 0xFF;
            s.append(c >= 0x20 && c < 0x7F ? (char) c : '?');
        }
        return s.toString().trim();
    }

    public boolean loaderRunning() { return loaderRunning; }

    /** Marks the loader as running without uploading it (only for a session we know uploaded it). */
    void assumeLoader(int chunk) { loaderRunning = true; readChunk = chunk; }

    public int readChunk() { return readChunk; }

    /** jl_ensure_loader: wl82loader.bin (already ciphered: sent raw) to 0x1C02000 in 512-byte blocks, then JUMP. */
    public void ensureLoader(byte[] loader) throws UsbError {
        if (loaderRunning) return;
        if (loader.length != LOADER_SIZE) throw new UsbError("loader de tamaño incorrecto");
        log.log(String.format("Subiendo el loader de JieLi (%d bytes) a %08X", LOADER_SIZE, LOADER_ADDR));
        byte[] block = new byte[IO_SIZE];
        for (int off = 0; off < LOADER_SIZE; off += IO_SIZE) {
            int n = Math.min(IO_SIZE, LOADER_SIZE - off);
            byte[] b = n == IO_SIZE ? block : new byte[n];
            System.arraycopy(loader, off, b, 0, n);
            byte[] a = new byte[9];
            be32(a, 0, LOADER_ADDR + off);
            a[4] = (byte) (n >> 8);
            a[5] = (byte) n;
            a[6] = 0;
            int crc = crc16(b, 0, n, 0);
            a[7] = (byte) crc;                            // LE
            a[8] = (byte) (crc >> 8);
            bot(cdb(CMD_WRITE_MEMORY, a, 9), false, b, n, T_CMD);
        }
        byte[] a = new byte[6];
        be32(a, 0, LOADER_ADDR);
        a[4] = (byte) (LOADER_ARG >> 8);
        a[5] = (byte) LOADER_ARG;
        exec(CMD_JUMP, a, 6, T_CMD);
        loaderRunning = true;
        log.log("Loader en marcha");
        try {                                             // read-only query; 512-byte reads if unsupported
            exec(CMD_GET_USB_BUFF_SIZE, null, 0, T_CMD);
            long size = (resp[2] & 0xFFL) << 24 | (resp[3] & 0xFF) << 16 | (resp[4] & 0xFF) << 8 | (resp[5] & 0xFF);
            long chunk = Math.min(size, READ_MAX);
            chunk -= chunk % IO_SIZE;
            if (chunk >= IO_SIZE) readChunk = (int) chunk;
            log.log("Buffer USB del loader: " + size + " bytes; lecturas de " + readChunk);
        } catch (UsbError e) {
            log.log("GET_USB_BUFF_SIZE no respondió (" + e.getMessage() + "): lecturas de 512");
        }
    }

    public static final class Info {
        public int chipKey, devType, flashId;
    }

    /** jl_info: READ_KEY (arg 0x00AC6900) and GET_ONLINE_DEVICE. */
    public Info info() throws UsbError {
        if (!loaderRunning) throw new UsbError("loader no está en marcha");
        Info i = new Info();
        byte[] a = new byte[4];
        be32(a, 0, 0x00AC6900);
        exec(CMD_READ_KEY, a, 4, T_CMD);
        // payload = resp[2:]; key = cipher(reverse(payload[4:6])) as u16 LE
        byte[] k = {resp[2 + 5], resp[2 + 4]};
        crcCipher(k, 0, 2);
        i.chipKey = (k[0] & 0xFF) | (k[1] & 0xFF) << 8;
        exec(CMD_GET_ONLINE_DEVICE, null, 0, T_CMD);
        i.devType = resp[2] & 0xFF;
        i.flashId = (resp[4] & 0xFF) | (resp[5] & 0xFF) << 8 | (resp[6] & 0xFF) << 16 | (resp[7] & 0xFF) << 24;
        return i;
    }

    /** jl_flash_read: len (<= READ_MAX) bytes at addr into buf[off..]. */
    public void flashRead(int addr, int len, byte[] buf, int off) throws UsbError {
        if (len <= 0 || len > READ_MAX) throw new UsbError("lectura de tamaño inválido");
        if (addr < 0 || addr + len > FLASH_SIZE) throw new UsbError("lectura fuera de la flash");
        if (!loaderRunning) throw new UsbError("loader no está en marcha");
        byte[] a = new byte[6];
        be32(a, 0, addr);
        a[4] = (byte) (len >> 8);
        a[5] = (byte) len;
        byte[] tmp = off == 0 && buf.length >= len ? buf : new byte[len];
        int got = bot(cdb(CMD_READ_FLASH, a, 6), true, tmp, len, T_CMD);
        if (got != len) throw new UsbError(String.format("lectura %06X+%d incompleta (%d)", addr, len, got));
        if (tmp != buf) System.arraycopy(tmp, 0, buf, off, len);
    }

    /** One 4 KiB sector, in readChunk() pieces. */
    public byte[] readSector(int addr) throws UsbError {
        byte[] s = new byte[SECTOR];
        for (int off = 0; off < SECTOR; off += readChunk) flashRead(addr + off, Math.min(readChunk, SECTOR - off), s, off);
        return s;
    }

    /** True for a whole 4 KiB sector inside [0x4000, 0x93000). The only addresses ever erased or written. */
    public static boolean writable(int addr) {
        return addr >= WRITE_MIN && addr < WRITE_END && (addr % SECTOR) == 0;
    }

    /** True for a whole 4 KiB sector inside the Bluetooth segment's window [0xEA000, 0xFC000). */
    public static boolean btWritable(int addr) {
        return addr >= 0xEA000 && addr < 0xFC000 && (addr % SECTOR) == 0;
    }

    public void eraseBtSector(int addr) throws UsbError {
        if (!btWritable(addr)) throw new IllegalArgumentException(String.format("borrado en %06X rechazado", addr));
        erase(addr);
    }

    public void programBtSector(int addr, byte[] data) throws UsbError {
        if (!btWritable(addr)) throw new IllegalArgumentException(String.format("escritura en %06X rechazada", addr));
        program(addr, data);
    }

    /** ERASE_SECTOR (one 4 KiB sector). Refused outside the firmware area. */
    public void eraseSector(int addr) throws UsbError {
        if (!writable(addr)) throw new IllegalArgumentException(String.format("borrado en %06X rechazado", addr));
        erase(addr);
    }

    private void erase(int addr) throws UsbError {
        if (!writable(addr) && !btWritable(addr)) throw new IllegalArgumentException(String.format("%06X fuera de las zonas permitidas", addr));
        if (!loaderRunning) throw new UsbError("loader no está en marcha");
        byte[] a = new byte[4];
        be32(a, 0, addr);
        exec(CMD_ERASE_SECTOR, a, 4, T_ERASE);
    }

    /** WRITE_FLASH of one erased sector, 512 bytes at a time with their CRC16 (no verify here). */
    public void programSector(int addr, byte[] data) throws UsbError {
        if (!writable(addr)) throw new IllegalArgumentException(String.format("escritura en %06X rechazada", addr));
        program(addr, data);
    }

    private void program(int addr, byte[] data) throws UsbError {
        if (!writable(addr) && !btWritable(addr)) throw new IllegalArgumentException(String.format("%06X fuera de las zonas permitidas", addr));
        if (data.length != SECTOR) throw new IllegalArgumentException("sector de tamaño incorrecto");
        if (!loaderRunning) throw new UsbError("loader no está en marcha");
        byte[] block = new byte[IO_SIZE];
        for (int off = 0; off < SECTOR; off += IO_SIZE) {
            System.arraycopy(data, off, block, 0, IO_SIZE);
            byte[] a = new byte[9];
            be32(a, 0, addr + off);
            a[4] = (byte) (IO_SIZE >> 8);
            a[5] = (byte) IO_SIZE;
            a[6] = 0;
            int crc = crc16(block, 0, IO_SIZE, 0);
            a[7] = (byte) crc;                            // LE
            a[8] = (byte) (crc >> 8);
            bot(cdb(CMD_WRITE_FLASH, a, 9), false, block, IO_SIZE, T_CMD);
        }
    }

    /** Keeps the loader alive (it resets the chip after ~3 s without a command): GET_ONLINE_DEVICE after 1 s idle. */
    public void keepalive() throws UsbError {
        if (!loaderRunning) return;
        if (System.currentTimeMillis() - lastCmdMs < 1000) return;
        exec(CMD_GET_ONLINE_DEVICE, null, 0, T_CMD);
    }

    public static String hex(byte[] d, int o, int n) {
        StringBuilder s = new StringBuilder();
        for (int i = o; i < o + n; i++) s.append(String.format("%02X", d[i] & 0xFF));
        return s.toString();
    }
}
