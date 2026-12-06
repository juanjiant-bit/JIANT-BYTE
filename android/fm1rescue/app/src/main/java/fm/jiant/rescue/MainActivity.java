// SPDX-License-Identifier: GPL-3.0-only
// FM-1 Rescue 2: one screen. The FM-1 in its chip's boot mode (WL80UBOOT, USB 4C4A:8057) plugged into the
// phone over OTG; step 1 "Diagnóstico" (read only: chip key, flash, boot head, what the firmware area holds),
// then a firmware to write (JIANT BYTE / JIANT FM, inside the app or downloaded from the public installers,
// only those for this chip's key), step 2 "Reparar" (0x4000..0x92FFF only, every sector verified; the
// Bluetooth segment at 0xEA000 only if asked). The protocol and the rules live in Uboot / Image / Catalog /
// Rescue (tested on a computer: test/run.sh); this is the screen, USB permission, network and threads.
package fm.jiant.rescue;

import android.app.Activity;
import android.app.AlertDialog;
import android.app.PendingIntent;
import android.content.BroadcastReceiver;
import android.content.ClipData;
import android.content.ClipboardManager;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.graphics.Color;
import android.graphics.Typeface;
import android.hardware.usb.UsbDevice;
import android.hardware.usb.UsbManager;
import android.os.Build;
import android.os.Bundle;
import android.os.Handler;
import android.os.Looper;
import android.util.TypedValue;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.RadioButton;
import android.widget.RadioGroup;
import android.widget.ScrollView;
import android.widget.TextView;
import android.widget.Toast;

import java.io.ByteArrayOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.net.HttpURLConnection;
import java.net.URL;
import java.text.SimpleDateFormat;
import java.util.ArrayList;
import java.util.Date;
import java.util.List;
import java.util.Locale;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.ScheduledExecutorService;
import java.util.concurrent.ScheduledThreadPoolExecutor;
import java.util.concurrent.TimeUnit;

public class MainActivity extends Activity {
    private static final String ACTION_PERMISSION = "fm.jiant.usbrescue.USB_PERMISSION";

    // one USB worker: every command to the FM-1 goes through it, the keep-alive included
    private static final ScheduledExecutorService worker = new ScheduledThreadPoolExecutor(1);
    private static final ExecutorService net = Executors.newSingleThreadExecutor();
    private static final StringBuilder logText = new StringBuilder();
    private static final List<Image> images = new ArrayList<>();       // embedded + downloaded, all checked
    private static final List<Catalog.Entry> published = new ArrayList<>();
    private static List<Image> offer = new ArrayList<>();
    private static Image chosen;
    private static byte[] loader;
    private static UsbLink link;
    private static Uboot uboot;
    private static Rescue rescue;
    private static volatile boolean busy, keepalive, diagOk, done, headVerified, loaded;
    private static int unitKey = -1;

    private final Handler ui = new Handler(Looper.getMainLooper());
    private UsbManager usb;
    private TextView status, fwInfo, report, progressText, logView, choiceInfo;
    private ProgressBar progress;
    private Button bDiag, bRepair, bFetch;
    private RadioGroup choices;
    private CheckBox cbBt;
    private LinearLayout choiceBox;
    private ScrollView logScroll;
    private Runnable afterPermission;

    // ------------------------------------------------------------------ screen

    private int dp(int v) {
        return (int) TypedValue.applyDimension(TypedValue.COMPLEX_UNIT_DIP, v, getResources().getDisplayMetrics());
    }

    private TextView text(LinearLayout parent, float sp, boolean bold) {
        TextView t = new TextView(this);
        t.setTextSize(TypedValue.COMPLEX_UNIT_SP, sp);
        if (bold) t.setTypeface(Typeface.DEFAULT_BOLD);
        t.setPadding(0, dp(4), 0, dp(4));
        t.setTextIsSelectable(true);
        parent.addView(t);
        return t;
    }

    private Button button(LinearLayout parent, String label) {
        Button b = new Button(this);
        b.setText(label);
        b.setAllCaps(false);
        b.setTextSize(TypedValue.COMPLEX_UNIT_SP, 18);
        parent.addView(b, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, LinearLayout.LayoutParams.WRAP_CONTENT));
        return b;
    }

    @Override
    protected void onCreate(Bundle b) {
        super.onCreate(b);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        usb = (UsbManager) getSystemService(Context.USB_SERVICE);

        ScrollView page = new ScrollView(this);
        LinearLayout col = new LinearLayout(this);
        col.setOrientation(LinearLayout.VERTICAL);
        col.setPadding(dp(16), dp(16), dp(16), dp(16));
        page.addView(col);

        TextView title = text(col, 22, true);
        title.setText("FM-1 USB Rescue " + BuildConfig.VERSION_NAME);
        fwInfo = text(col, 13, false);
        status = text(col, 18, true);
        bDiag = button(col, "1. Diagnóstico (solo lee)");
        report = text(col, 13, false);
        report.setTypeface(Typeface.MONOSPACE);

        choiceBox = new LinearLayout(this);
        choiceBox.setOrientation(LinearLayout.VERTICAL);
        col.addView(choiceBox);
        TextView ct = text(choiceBox, 16, true);
        ct.setText("Firmware a escribir");
        choices = new RadioGroup(this);
        choiceBox.addView(choices);
        choiceInfo = text(choiceBox, 13, false);
        bFetch = new Button(this);
        bFetch.setText("Buscar versiones publicadas (internet)");
        bFetch.setAllCaps(false);
        choiceBox.addView(bFetch);
        cbBt = new CheckBox(this);
        cbBt.setText("También escribir el segmento Bluetooth (0xEA000) del paquete. Sin marcar: después terminá con el"
                + " instalador web (recomendado).");
        choiceBox.addView(cbBt);
        choiceBox.setVisibility(View.GONE);

        bRepair = button(col, "2. Reparar");
        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(1000);
        col.addView(progress, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(24)));
        progressText = text(col, 14, false);

        LinearLayout row = new LinearLayout(this);
        row.setOrientation(LinearLayout.HORIZONTAL);
        TextView logTitle = new TextView(this);
        logTitle.setText("Registro");
        logTitle.setTypeface(Typeface.DEFAULT_BOLD);
        row.addView(logTitle, new LinearLayout.LayoutParams(0, LinearLayout.LayoutParams.WRAP_CONTENT, 1));
        Button copy = new Button(this);
        copy.setText("Copiar registro");
        copy.setAllCaps(false);
        row.addView(copy);
        col.addView(row);
        logScroll = new ScrollView(this);
        logView = new TextView(this);
        logView.setTypeface(Typeface.MONOSPACE);
        logView.setTextSize(TypedValue.COMPLEX_UNIT_SP, 11);
        logView.setTextIsSelectable(true);
        logScroll.addView(logView);
        col.addView(logScroll, new LinearLayout.LayoutParams(LinearLayout.LayoutParams.MATCH_PARENT, dp(320)));
        TextView legal = text(col, 11, false);
        legal.setText("GPL-3.0. Escribe paquetes publicados de JIANT BYTE y JIANT FM (juanjiant-bit.github.io)."
                + " Protocolo del rescate RP2040 de JIANT FM; loader de JieLi de jl-uboot-tool (kagaimiq, MIT): licencias en assets/.");
        setContentView(page);

        bDiag.setOnClickListener(v -> withDevice(this::runDiagnosis));
        bRepair.setOnClickListener(v -> confirmRepair());
        bFetch.setOnClickListener(v -> fetchList());
        choices.setOnCheckedChangeListener((g, id) -> {
            if (id >= 0 && id < offer.size()) { chosen = offer.get(id); describeChoice(); }
            refresh();
        });
        copy.setOnClickListener(v -> {
            ClipboardManager cm = (ClipboardManager) getSystemService(Context.CLIPBOARD_SERVICE);
            cm.setPrimaryClip(ClipData.newPlainText("FM-1 USB Rescue", logText.toString()));
            Toast.makeText(this, "Registro copiado", Toast.LENGTH_SHORT).show();
        });

        IntentFilter perm = new IntentFilter(ACTION_PERMISSION);
        IntentFilter sys = new IntentFilter(UsbManager.ACTION_USB_DEVICE_DETACHED);
        sys.addAction(UsbManager.ACTION_USB_DEVICE_ATTACHED);
        if (Build.VERSION.SDK_INT >= 33) {
            registerReceiver(permReceiver, perm, Context.RECEIVER_NOT_EXPORTED);
            registerReceiver(usbReceiver, sys, Context.RECEIVER_EXPORTED);       // (system broadcasts only)
        } else {
            registerReceiver(permReceiver, perm);
            registerReceiver(usbReceiver, sys);
        }

        if (logText.length() == 0) {
            log("FM-1 USB Rescue " + BuildConfig.VERSION_NAME + " — " + Build.MANUFACTURER + " " + Build.MODEL
                    + ", Android " + Build.VERSION.RELEASE + " (API " + Build.VERSION.SDK_INT + ")");
        } else {
            logView.setText(logText);
        }
        loadImages();
        if (diagOk) showChoices();
        refresh();
    }

    @Override protected void onNewIntent(Intent i) { super.onNewIntent(i); refresh(); }
    @Override protected void onResume() { super.onResume(); refresh(); }

    @Override
    protected void onDestroy() {
        try { unregisterReceiver(permReceiver); } catch (Exception ignored) { }
        try { unregisterReceiver(usbReceiver); } catch (Exception ignored) { }
        super.onDestroy();
    }

    @Override
    public void onBackPressed() {
        if (busy) {
            Toast.makeText(this, "Esperá a que termine. No desenchufes nada.", Toast.LENGTH_LONG).show();
            return;
        }
        super.onBackPressed();
    }

    // ------------------------------------------------------------------ log / state

    private void log(String s) {
        String line = new SimpleDateFormat("HH:mm:ss", Locale.US).format(new Date()) + " " + s + "\n";
        synchronized (logText) { logText.append(line); }
        ui.post(() -> {
            logView.append(line);
            logScroll.post(() -> logScroll.fullScroll(View.FOCUS_DOWN));
        });
    }

    private void setStatus(String s, int color) {
        ui.post(() -> { status.setText(s); status.setTextColor(color); });
    }

    private static final int RED = Color.rgb(0xC6, 0x28, 0x28), GREEN = Color.rgb(0x2E, 0x7D, 0x32),
            AMBER = Color.rgb(0xB2, 0x6A, 0x00), GREY = Color.DKGRAY;

    private UsbDevice findUboot() {
        for (UsbDevice d : usb.getDeviceList().values()) if (UsbLink.isUboot(d)) return d;
        return null;
    }

    private void refresh() {
        ui.post(() -> {
            UsbDevice d = findUboot();
            boolean ready = loaded && d != null && !busy;
            bDiag.setEnabled(ready);
            bRepair.setEnabled(ready && diagOk && chosen != null && !done);
            bFetch.setEnabled(!busy);
            if (busy || !loaded) return;
            if (done) { status.setText("¡Listo! Desenchufá, apagá y prendé el FM-1."); status.setTextColor(GREEN); return; }
            if (d == null) {
                String other = "";
                for (UsbDevice x : usb.getDeviceList().values())
                    other += String.format(" Hay conectado %04X:%04X, que no es el modo UBOOT.", x.getVendorId(), x.getProductId());
                status.setText("Conectá el FM-1 en modo UBOOT (USB 4C4A:8057) con el adaptador OTG." + other);
                status.setTextColor(GREY);
            } else if (!diagOk) {
                status.setText("FM-1 en modo UBOOT conectado. Apretá 1. Diagnóstico.");
                status.setTextColor(GREY);
            } else if (chosen == null) {
                status.setText("Diagnóstico OK. Elegí el firmware a escribir.");
                status.setTextColor(GREEN);
            } else {
                status.setText("Diagnóstico OK. Mandá la captura; después apretá 2. Reparar.");
                status.setTextColor(headVerified ? GREEN : AMBER);
            }
        });
    }

    private void loadImages() {
        if (loaded) { showFw(); return; }
        worker.execute(() -> {
            try {
                byte[] ldr = asset(Image.LOADER_ASSET);
                Image.checkLoader(ldr);
                loader = ldr;
                log("Loader wl82loader.bin sha256 " + Image.LOADER_SHA256 + " ✓");
                for (String[] e : Image.EMBEDDED) {
                    Image i = Image.load(asset(e[0]), e[1], "integrado", e[2]);
                    synchronized (images) { images.add(i); }
                    log(String.format("Integrado: %s, %s, clave %04X, paquete sha256 %s… ✓, zona %s…%s%s", i.name, i.identity,
                            i.chipKey, i.pkgSha256.substring(0, 16), i.regionSha256.substring(0, 16),
                            i.bt != null ? ", con segmento Bluetooth" : "", i.hasC2 ? ", con segundo segmento (no se escribe)" : ""));
                }
                loaded = true;
                ui.post(this::showFw);
            } catch (Exception e) {
                log("ERROR: " + e.getMessage());
                setStatus("La app está dañada: " + e.getMessage() + ". No se puede usar.", RED);
            }
            refresh();
        });
    }

    private void showFw() {
        StringBuilder s = new StringBuilder("Dentro de la app (sin internet): ");
        synchronized (images) {
            for (int i = 0; i < Image.EMBEDDED.length && i < images.size(); i++) s.append(i > 0 ? ", " : "").append(images.get(i).name);
        }
        s.append(". Solo se escribe 0x4000–0x92FFF; la cabecera de arranque y tus datos no se tocan.");
        fwInfo.setText(s);
    }

    private byte[] asset(String name) throws IOException {
        try (InputStream in = getAssets().open(name)) {
            return readAll(in, 4 << 20);
        }
    }

    private static byte[] readAll(InputStream in, int max) throws IOException {
        ByteArrayOutputStream o = new ByteArrayOutputStream();
        byte[] b = new byte[65536];
        for (int n; (n = in.read(b)) > 0; ) {
            o.write(b, 0, n);
            if (o.size() > max) throw new IOException("demasiado grande");
        }
        return o.toByteArray();
    }

    // ------------------------------------------------------------------ firmware choice

    private void showChoices() {
        ui.post(() -> {
            choices.removeAllViews();
            for (int i = 0; i < offer.size(); i++) {
                Image im = offer.get(i);
                RadioButton r = new RadioButton(this);
                r.setId(i);
                r.setText(im.name + ("integrado".equals(im.source) ? " (en la app)" : " (bajado)")
                        + (im.hashPublished ? "" : " — sin hash publicado"));
                choices.addView(r);
                if (im == chosen) r.setChecked(true);
            }
            choiceBox.setVisibility(diagOk ? View.VISIBLE : View.GONE);
            describeChoice();
        });
    }

    private void describeChoice() {
        Image c = chosen;
        if (c == null) { choiceInfo.setText(""); return; }
        choiceInfo.setText(String.format("%s: identidad %s, clave %04X, paquete sha256 %s…%s. Zona 0x4000–0x92FFF sha256 %s…%s%s",
                c.name, c.identity, c.chipKey, c.pkgSha256.substring(0, 16),
                c.hashPublished ? " ✓" : " (JIANT FM no publica hashes: comprobado por sus CRC)",
                c.regionSha256.substring(0, 16),
                c.bt != null ? ". Trae segmento Bluetooth." : ". Sin segmento Bluetooth.",
                c.hasC2 ? " Trae un segundo segmento de código que esta app no escribe." : ""));
        cbBt.setEnabled(c.bt != null);
        if (c.bt == null) cbBt.setChecked(false);
    }

    private void rebuildOffer() {
        List<Image> o = new ArrayList<>();
        synchronized (images) { for (Image i : images) if (i.chipKey == unitKey) o.add(i); }
        offer = o;
        if (chosen != null && !o.contains(chosen)) chosen = null;
        showChoices();
    }

    private final Catalog.Fetcher http = url -> {
        HttpURLConnection c = (HttpURLConnection) new URL(url).openConnection();
        c.setConnectTimeout(15000);
        c.setReadTimeout(30000);
        c.setInstanceFollowRedirects(false);
        try {
            if (c.getResponseCode() != 200) throw new IOException("HTTP " + c.getResponseCode());
            try (InputStream in = c.getInputStream()) { return readAll(in, Catalog.MAX_PKG + 1); }
        } finally {
            c.disconnect();
        }
    };

    private void fetchList() {
        bFetch.setEnabled(false);
        log("— Versiones publicadas —");
        net.execute(() -> {
            List<Catalog.Entry> l = Catalog.list(http, this::log);
            synchronized (published) { published.clear(); published.addAll(l); }
            ui.post(() -> {
                bFetch.setEnabled(true);
                if (l.isEmpty()) { Toast.makeText(this, "No se pudo bajar la lista (¿hay internet?)", Toast.LENGTH_LONG).show(); return; }
                String[] names = new String[l.size()];
                for (int i = 0; i < l.size(); i++) names[i] = l.get(i).name() + (l.get(i).sha256 == null ? " (sin hash publicado)" : "");
                new AlertDialog.Builder(this).setTitle("Bajar y comprobar")
                        .setItems(names, (dlg, which) -> fetchOne(l.get(which)))
                        .setNegativeButton("Cancelar", null).show();
            });
        });
    }

    private void fetchOne(Catalog.Entry e) {
        log("Bajando " + e.url);
        net.execute(() -> {
            try {
                Image im = Catalog.fetch(http, e);
                log(String.format("Bajado y comprobado: %s, %s, clave %04X, sha256 %s%s", im.name, im.identity, im.chipKey,
                        im.pkgSha256, im.hashPublished ? " = el publicado ✓" : " (sin hash publicado: CRC ✓)"));
                synchronized (images) { images.add(im); }
                if (im.chipKey != unitKey) log(String.format("No se ofrece: es para la clave %04X y el chip tiene %04X", im.chipKey, unitKey));
                else chosen = im;
                rebuildOffer();
            } catch (Exception x) {
                log("Rechazado " + e.name() + ": " + x.getMessage());
                ui.post(() -> Toast.makeText(this, "Rechazado: " + x.getMessage(), Toast.LENGTH_LONG).show());
            }
            refresh();
        });
    }

    // ------------------------------------------------------------------ USB

    private final BroadcastReceiver permReceiver = new BroadcastReceiver() {
        @Override public void onReceive(Context c, Intent i) {
            UsbDevice d = i.getParcelableExtra(UsbManager.EXTRA_DEVICE);
            boolean ok = i.getBooleanExtra(UsbManager.EXTRA_PERMISSION_GRANTED, false) || (d != null && usb.hasPermission(d));
            log("Permiso USB: " + (ok ? "concedido" : "denegado"));
            Runnable r = afterPermission;
            afterPermission = null;
            if (ok && r != null) r.run();
            else if (!ok) setStatus("Sin permiso USB: apretá de nuevo y aceptá el aviso de Android.", RED);
        }
    };

    private final BroadcastReceiver usbReceiver = new BroadcastReceiver() {
        @Override public void onReceive(Context c, Intent i) {
            UsbDevice d = i.getParcelableExtra(UsbManager.EXTRA_DEVICE);
            if (UsbManager.ACTION_USB_DEVICE_DETACHED.equals(i.getAction())) {
                if (d != null && link != null && d.getDeviceId() == link.device.getDeviceId()) {
                    log("El FM-1 se desconectó del USB");
                    Rescue r = rescue;
                    if (r != null) r.cancel = true;
                    worker.execute(MainActivity::closeLink);
                }
            } else if (d != null && UsbLink.isUboot(d)) {
                log(String.format("Conectado %04X:%04X (modo UBOOT)", d.getVendorId(), d.getProductId()));
            }
            refresh();
        }
    };

    private static void closeLink() {
        keepalive = false;
        if (link != null) link.close();
        link = null;
        uboot = null;
        rescue = null;
    }

    private void withDevice(Runnable action) {
        UsbDevice d = findUboot();
        if (d == null) { refresh(); return; }
        if (usb.hasPermission(d)) { action.run(); return; }
        afterPermission = action;
        Intent i = new Intent(ACTION_PERMISSION).setPackage(getPackageName());
        int flags = Build.VERSION.SDK_INT >= 31 ? PendingIntent.FLAG_MUTABLE : 0;
        usb.requestPermission(d, PendingIntent.getBroadcast(this, 0, i, flags));
        log("Pidiendo permiso USB…");
    }

    private boolean ensureLink() {
        UsbDevice d = findUboot();
        if (d == null) { log("No hay ningún FM-1 en modo UBOOT conectado"); return false; }
        if (link != null && link.device.getDeviceId() == d.getDeviceId()) return true;
        closeLink();
        try {
            link = UsbLink.open(usb, d, this::log);
            uboot = new Uboot(link, this::log);
            rescue = new Rescue(uboot, loader, this::log);
            return true;
        } catch (IOException e) {
            log("ERROR USB: " + e.getMessage());
            return false;
        }
    }

    private void startKeepalive() {
        if (keepalive) return;
        keepalive = true;
        worker.scheduleWithFixedDelay(new Runnable() {
            @Override public void run() {
                if (!keepalive) throw new RuntimeException("stop");       // ends this schedule
                if (busy || uboot == null) return;
                try { uboot.keepalive(); } catch (Exception e) { log("keep-alive: " + e.getMessage()); }
            }
        }, 700, 700, TimeUnit.MILLISECONDS);
    }

    private final Rescue.Progress prog = (phase, d, t) -> ui.post(() -> {
        progress.setProgress(t == 0 ? 0 : d * 1000 / t);
        progressText.setText(phase + ": " + d + " / " + t);
    });

    // ------------------------------------------------------------------ step 1

    private void runDiagnosis() {
        busy = true;
        refresh();
        setStatus("Diagnóstico: leyendo… (no escribe nada)", AMBER);
        ui.post(() -> report.setText(""));
        log("— Diagnóstico (solo lectura) —");
        worker.execute(() -> {
            try {
                if (!ensureLink()) { setStatus("No se pudo abrir el FM-1. Desenchufá y volvé a enchufar.", RED); return; }
                rescue.cancel = false;
                List<Image> cands;
                synchronized (images) { cands = new ArrayList<>(images); }
                Rescue.Report r = rescue.diagnose(cands, prog);
                StringBuilder s = new StringBuilder();
                for (String l : r.lines) { s.append(l).append('\n'); log(l); }
                String text = s.toString();
                ui.post(() -> { report.setText(text); report.setTextColor(r.ok ? Color.BLACK : RED); });
                if (uboot.loaderRunning()) startKeepalive();
                unitKey = rescue.unitChipKey;
                headVerified = rescue.headVerified;
                diagOk = r.ok;
                if (r.ok) {
                    rebuildOffer();                       // (no default: the owner picks FM or BYTE)
                    setStatus(headVerified ? "Diagnóstico OK. Mandá una captura de esta pantalla; después elegí el firmware y apretá 2. Reparar."
                            : "Diagnóstico OK, pero la cabecera de este FM-1 no es la de la V15: NO verificado. Mandá una captura antes de reparar.",
                            headVerified ? GREEN : AMBER);
                } else {
                    showChoices();
                    setStatus("Diagnóstico: algo no es lo esperado. NO repares; mandá una captura y el registro.", RED);
                }
            } catch (Exception e) {
                log("ERROR: " + e.getMessage());
                setStatus("Error en el diagnóstico (no se escribió nada): " + e.getMessage()
                        + ". Desenchufá y volvé a enchufar el FM-1 y probá otra vez.", RED);
                closeLink();
            } finally {
                busy = false;
                refresh();
            }
        });
    }

    // ------------------------------------------------------------------ step 2

    private void confirmRepair() {
        Image c = chosen;
        if (c == null) return;
        boolean bt = cbBt.isChecked() && c.bt != null;
        String msg = "Se escribe " + c.name + " solo en la zona del firmware (0x4000–0x92FFF), sector por sector, releyendo cada uno."
                + (bt ? " También el segmento Bluetooth en 0xEA000." : "")
                + " La cabecera de arranque y tus datos (proyectos, ajustes) no se tocan.\n\n"
                + "Tarda unos minutos. No desenchufes el cable ni apagues el FM-1 hasta que diga «¡Listo!».";
        if (!headVerified)
            msg = "ATENCIÓN: la cabecera de arranque de este FM-1 no es la de la V15 (por ejemplo, vino de fábrica con la V16)."
                    + " JIANT arranca con la cabecera de la V16 según su documentación, pero este rescate NO está verificado con ella.\n\n" + msg;
        new AlertDialog.Builder(this)
                .setTitle("¿Reparar el FM-1?")
                .setMessage(msg)
                .setPositiveButton(headVerified ? "Reparar" : "Reparar igual", (dlg, w) -> withDevice(() -> runRepair(c, bt)))
                .setNegativeButton("Cancelar", null)
                .show();
    }

    private void runRepair(Image img, boolean bt) {
        busy = true;
        refresh();
        setStatus("Reparando… No desenchufes nada ni apagues el FM-1.", AMBER);
        log("— Reparar: " + img.name + (bt ? " + segmento Bluetooth" : "") + " —");
        worker.execute(() -> {
            long t0 = System.currentTimeMillis();
            try {
                if (!ensureLink()) {
                    setStatus("No se pudo abrir el FM-1. Desenchufá y volvé a enchufar el cable, y apretá Reparar de nuevo.", RED);
                    return;
                }
                rescue.cancel = false;
                link.quiet();
                rescue.repair(img, bt, prog);
                done = true;
                keepalive = false;
                log(String.format("LISTO en %.0f s: %d sectores escritos, %d ya estaban bien, %d reintentos; Bluetooth: %s.",
                        (System.currentTimeMillis() - t0) / 1000.0, rescue.sectorsWritten, rescue.sectorsSame, rescue.verifyRetries,
                        bt ? rescue.btWritten + " sectores" : "no se escribió"));
                boolean partial = (img.bt != null && !bt) || img.hasC2;
                setStatus("¡Listo! Desenchufá, apagá y prendé el FM-1." + (partial
                        ? " Si avisa que falta la parte Bluetooth, terminá con el instalador web de JIANT (vuelve a instalar la misma versión completa)." : ""), GREEN);
            } catch (Rescue.Failed e) {
                log("ERROR: " + e.getMessage());
                if (!e.wroteSomething) {
                    setStatus("No se escribió nada: " + e.getMessage() + ". Si el FM-1 se reinició, esperá a que vuelva a"
                            + " aparecer en modo UBOOT (o apagalo y prendelo) y apretá 1. Diagnóstico otra vez.", RED);
                } else if (e.getMessage().contains("4 KiB")) {
                    setStatus("Detenido por seguridad: " + e.getMessage(), RED);
                } else if (link == null || findUboot() == null) {
                    setStatus("Se cortó la conexión con el FM-1 (la reparación quedó a medias, la cabecera está intacta). "
                            + "Volvé a enchufarlo; cuando aparezca otra vez en modo UBOOT apretá Reparar de nuevo: sigue donde quedó.", RED);
                } else {
                    setStatus("Error: " + e.getMessage() + ". No lo desenchufes, apretá Reparar de nuevo: sigue donde quedó.", RED);
                }
            } catch (Exception e) {
                log("ERROR: " + e);
                setStatus("Error: " + e.getMessage() + ". No lo desenchufes, apretá Reparar de nuevo: sigue donde quedó.", RED);
            } finally {
                if (!done && uboot != null && uboot.loaderRunning()) startKeepalive();
                busy = false;
                refresh();
            }
        });
    }
}
