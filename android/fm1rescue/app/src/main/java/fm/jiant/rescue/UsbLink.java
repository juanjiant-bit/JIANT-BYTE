// SPDX-License-Identifier: GPL-3.0-only
// FM-1 Rescue: Android's USB host API as the Uboot transport. The FM-1 in boot mode is a
// mass-storage device (class 8, Bulk-Only): its interface is claimed with force (Android's own
// usb-storage driver lets go of it) and spoken to directly over its two bulk endpoints.
package fm.jiant.rescue;

import android.hardware.usb.UsbConstants;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbDeviceConnection;
import android.hardware.usb.UsbEndpoint;
import android.hardware.usb.UsbInterface;
import android.hardware.usb.UsbManager;

import java.io.IOException;

final class UsbLink implements Uboot.Transport {
    static final int VID = 0x4C4A, PID_UBOOT = 0x8057;

    final UsbDevice device;
    private final UsbDeviceConnection c;
    private final UsbInterface itf;
    private final UsbEndpoint in, out;
    private final Uboot.Log log;
    /** Every transfer logged (time, call, n) for the first ones; then only the failures. */
    private int verbose = 400;
    private final long t0 = System.currentTimeMillis();

    private UsbLink(UsbDevice d, UsbDeviceConnection c, UsbInterface itf, UsbEndpoint in, UsbEndpoint out, Uboot.Log log) {
        this.device = d; this.c = c; this.itf = itf; this.in = in; this.out = out; this.log = log;
    }

    private int trace(String what, int n, boolean failed) {
        if (verbose > 0 || failed) {
            if (verbose > 0) verbose--;
            log.log(String.format("  [%6d ms] %s -> %d", System.currentTimeMillis() - t0, what, n));
        }
        return n;
    }

    /** Fewer lines once the link works (the write logs only failures). */
    void quiet() { verbose = 0; }

    static boolean isUboot(UsbDevice d) {
        return d.getVendorId() == VID && d.getProductId() == PID_UBOOT;
    }

    static UsbLink open(UsbManager m, UsbDevice d, Uboot.Log log) throws IOException {
        UsbInterface itf = null;
        UsbEndpoint in = null, out = null;
        for (int i = 0; i < d.getInterfaceCount() && itf == null; i++) {
            UsbInterface f = d.getInterface(i);
            if (f.getInterfaceClass() != UsbConstants.USB_CLASS_MASS_STORAGE) continue;
            UsbEndpoint ei = null, eo = null;
            for (int k = 0; k < f.getEndpointCount(); k++) {
                UsbEndpoint e = f.getEndpoint(k);
                if (e.getType() != UsbConstants.USB_ENDPOINT_XFER_BULK) continue;
                if (e.getDirection() == UsbConstants.USB_DIR_IN) ei = e; else eo = e;
            }
            if (ei != null && eo != null) { itf = f; in = ei; out = eo; }
        }
        if (itf == null) throw new IOException("el FM-1 no tiene interfaz de almacenamiento masivo con endpoints bulk");
        UsbDeviceConnection c = m.openDevice(d);
        if (c == null) throw new IOException("no se pudo abrir el dispositivo USB");
        if (!c.claimInterface(itf, true)) {
            c.close();
            throw new IOException("no se pudo tomar la interfaz USB");
        }
        log.log(String.format("USB: %04X:%04X interfaz %d, bulk IN %02X (%d B) OUT %02X (%d B)", d.getVendorId(),
                d.getProductId(), itf.getId(), in.getAddress(), in.getMaxPacketSize(), out.getAddress(), out.getMaxPacketSize()));
        UsbLink l = new UsbLink(d, c, itf, in, out, log);
        // as the RP2040 rescue (pio_host.c get_max_lun): GET MAX LUN before the first CBW; a STALL is allowed
        byte[] lun = new byte[1];
        int n = l.trace("GET MAX LUN", c.controlTransfer(0xA1, 0xFE, 0, itf.getId(), lun, 1, 1000), false);
        log.log("GET MAX LUN: " + (n == 1 ? String.valueOf(lun[0]) : "sin respuesta (normal)"));
        return l;
    }

    void close() {
        try { c.releaseInterface(itf); } catch (Exception ignored) { }
        try { c.close(); } catch (Exception ignored) { }
    }

    @Override public int bulkOut(byte[] buf, int len, int timeoutMs) {
        int n = c.bulkTransfer(out, buf, 0, len, timeoutMs);
        return trace("bulkOut " + len + (len == 31 ? " CBW " + Uboot.hex(buf, 15, 6) : "") + " t" + timeoutMs, n, n != len);
    }

    @Override public int bulkIn(byte[] buf, int off, int len, int timeoutMs) {
        int n = c.bulkTransfer(in, buf, off, len, timeoutMs);
        return trace("bulkIn " + len + " t" + timeoutMs + (n > 0 && n <= 16 ? " " + Uboot.hex(buf, off, n) : ""), n, n < 0 && timeoutMs > 200);
    }

    @Override public boolean clearHalt(boolean inEp) {
        // CLEAR_FEATURE(ENDPOINT_HALT) to the endpoint
        return trace("CLEAR_FEATURE(HALT) " + (inEp ? "IN" : "OUT"),
                c.controlTransfer(0x02, 0x01, 0, (inEp ? in : out).getAddress(), null, 0, 1000), false) >= 0;
    }

    @Override public boolean massStorageReset() {
        return trace("MASS STORAGE RESET", c.controlTransfer(0x21, 0xFF, 0, itf.getId(), null, 0, 1000), false) >= 0;
    }

    @Override public boolean resetToggles() {
        boolean ok = c.setInterface(itf);                 // usbfs SET_INTERFACE: host toggles reset too
        trace("SET_INTERFACE " + itf.getId(), ok ? 0 : -1, false);
        return ok;
    }

    @Override public int maxPacketIn() {
        return in.getMaxPacketSize();
    }
}
