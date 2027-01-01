package rec.highsky.disneyskate;

import android.app.Activity;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.AssetManager;
import android.net.Uri;
import android.os.Bundle;
import android.os.ParcelFileDescriptor;
import android.os.StatFs;
import android.view.Gravity;
import android.view.View;
import android.view.WindowManager;
import android.widget.Button;
import android.widget.CheckBox;
import android.widget.LinearLayout;
import android.widget.ProgressBar;
import android.widget.ScrollView;
import android.widget.TextView;

import java.io.File;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.OutputStream;
import java.nio.charset.StandardCharsets;

/** First screen: asks for the player's disc image once, then offers the options and starts the game. */
public final class SetupActivity extends Activity {
    private static final int PICK_ISO = 1;
    private static final long NEEDED_BYTES = 3500L * 1024 * 1024;
    private static final String[] STEPS = {"Copiando o disco", "Convertendo efeitos e vozes", "Convertendo músicas"};

    private static boolean importing;
    private static SetupActivity current;

    private TextView status;
    private ProgressBar progress;
    private Button choose;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        if (ready()) {
            showOptions();
            return;
        }
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setGravity(Gravity.CENTER);
        int pad = (int) (32 * getResources().getDisplayMetrics().density);
        layout.setPadding(pad, pad, pad, pad);
        status = new TextView(this);
        status.setTextSize(18);
        status.setGravity(Gravity.CENTER);
        status.setText("Disney's Extreme Skate Adventure\n\nEscolha a ISO do seu jogo (versão americana).\n"
                + "A preparação é feita uma vez e usa cerca de 3,3 GB.");
        progress = new ProgressBar(this, null, android.R.attr.progressBarStyleHorizontal);
        progress.setMax(100);
        progress.setVisibility(View.INVISIBLE);
        choose = new Button(this);
        choose.setText("Escolher ISO");
        choose.setOnClickListener(v -> {
            Intent intent = new Intent(Intent.ACTION_OPEN_DOCUMENT);
            intent.addCategory(Intent.CATEGORY_OPENABLE);
            intent.setType("*/*");
            startActivityForResult(intent, PICK_ISO);
        });
        layout.addView(status);
        layout.addView(progress);
        layout.addView(choose);
        setContentView(layout);
        current = this;
        if (importing) showImporting();
    }

    @Override
    protected void onDestroy() {
        if (current == this) current = null;
        super.onDestroy();
    }

    private File root() {
        return getExternalFilesDir(null);
    }

    private boolean ready() {
        File root = root();
        return root != null && new File(root, "original/extracted/SLUS_206.07").isFile()
                && new File(root, "assets/native/audio/catalog.tsv").isFile();
    }

    private void showOptions() {
        final SharedPreferences saved = getSharedPreferences("options", MODE_PRIVATE);
        LinearLayout layout = new LinearLayout(this);
        layout.setOrientation(LinearLayout.VERTICAL);
        layout.setGravity(Gravity.CENTER_HORIZONTAL);
        int pad = (int) (24 * getResources().getDisplayMetrics().density);
        layout.setPadding(pad, pad, pad, pad);
        TextView title = new TextView(this);
        title.setTextSize(20);
        title.setGravity(Gravity.CENTER);
        title.setText("Disney's Extreme Skate Adventure");
        final Button play = new Button(this);
        play.setText("Jogar");
        final CheckBox cj = option("Mod: CJ", saved.getBoolean("cj", false));
        final CheckBox dante = option("Mod: Dante", saved.getBoolean("dante", false));
        final CheckBox software = option("Desenhar sem a placa de vídeo (lento; use se a imagem sair errada)",
                saved.getBoolean("software", false));
        final CheckBox fill = option("Preencher a tela toda (menus e vídeos ficam um pouco mais largos)",
                saved.getBoolean("fill", true));
        layout.addView(title);
        layout.addView(fill);
        layout.addView(cj);
        layout.addView(dante);
        layout.addView(software);
        layout.addView(play);
        ScrollView scroll = new ScrollView(this);
        scroll.setFillViewport(true);
        scroll.addView(layout);
        setContentView(scroll);
        play.setOnClickListener(v -> {
            play.setEnabled(false);
            play.setText("Preparando...");
            saved.edit().putBoolean("cj", cj.isChecked()).putBoolean("dante", dante.isChecked())
                    .putBoolean("software", software.isChecked()).putBoolean("fill", fill.isChecked()).apply();
            final String mods = cj.isChecked() && dante.isChecked() ? "cj,dante"
                    : cj.isChecked() ? "cj" : dante.isChecked() ? "dante" : "";
            final String config = "DISNEY_MODS_ATIVOS=" + mods + "\nDISNEY_RENDERER="
                    + (software.isChecked() ? "software" : "gpu") + "\nDISNEY_ASPECT="
                    + (fill.isChecked() ? screenAspect() : 16f / 9f) + "\n";
            new Thread(() -> {
                String error = null;
                try {
                    prepare(config);
                } catch (IOException e) {
                    error = e.getMessage();
                }
                final String failed = error;
                runOnUiThread(() -> {
                    if (failed != null) {
                        title.setText("Não foi possível preparar os arquivos: " + failed);
                        play.setText("Jogar");
                        play.setEnabled(true);
                        return;
                    }
                    startActivity(new Intent(this, GameActivity.class));
                    finish();
                });
            }, "game-files").start();
        });
    }

    /** Width over height of the whole screen, held sideways. */
    @SuppressWarnings("deprecation")
    private float screenAspect() {
        android.util.DisplayMetrics screen = new android.util.DisplayMetrics();
        getWindowManager().getDefaultDisplay().getRealMetrics(screen);
        return (float) Math.max(screen.widthPixels, screen.heightPixels)
                / Math.min(screen.widthPixels, screen.heightPixels);
    }

    private CheckBox option(String text, boolean checked) {
        CheckBox box = new CheckBox(this);
        box.setText(text);
        box.setChecked(checked);
        return box;
    }

    /** Copies what the APK carries for the game (languages and mods) and writes the chosen options. */
    private void prepare(String config) throws IOException {
        File root = root();
        if (root == null) throw new IOException("armazenamento indisponível");
        // The files only change with a new APK, so they are copied once per installed version.
        File marker = new File(root, "apk-files-version");
        String version;
        try {
            version = Long.toString(getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime);
        } catch (android.content.pm.PackageManager.NameNotFoundException e) {
            throw new IOException(e);
        }
        if (!marker.isFile() || !read(marker).equals(version)) {
            copyAssets(getAssets(), "languages", new File(root, "languages"));
            copyAssets(getAssets(), "mods", new File(root, "mods"));
            write(marker, version);
        }
        write(new File(root, "android.cfg"), config);
    }

    private static String read(File file) throws IOException {
        try (InputStream in = new java.io.FileInputStream(file)) {
            byte[] buffer = new byte[64];
            int count = in.read(buffer);
            return count > 0 ? new String(buffer, 0, count, StandardCharsets.UTF_8) : "";
        }
    }

    private static void write(File file, String text) throws IOException {
        try (OutputStream out = new FileOutputStream(file)) {
            out.write(text.getBytes(StandardCharsets.UTF_8));
        }
    }

    private static void copyAssets(AssetManager assets, String from, File to) throws IOException {
        String[] children = assets.list(from);
        if (children != null && children.length > 0) {
            if (!to.isDirectory() && !to.mkdirs()) throw new IOException("mkdir " + to);
            for (String child : children) copyAssets(assets, from + "/" + child, new File(to, child));
            return;
        }
        try (InputStream in = assets.open(from); OutputStream out = new FileOutputStream(to)) {
            byte[] buffer = new byte[65536];
            for (int count; (count = in.read(buffer)) > 0; ) out.write(buffer, 0, count);
        }
    }

    private void showImporting() {
        choose.setVisibility(View.GONE);
        progress.setVisibility(View.VISIBLE);
        status.setText("Preparando o jogo...\nMantenha o app aberto.");
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
    }

    @Override
    protected void onActivityResult(int request, int result, Intent data) {
        if (request != PICK_ISO || result != RESULT_OK || data == null || importing) return;
        final Uri uri = data.getData();
        File root = root();
        if (root == null) {
            status.setText("O armazenamento do aparelho não está disponível.");
            return;
        }
        if (new StatFs(root.getPath()).getAvailableBytes() < NEEDED_BYTES
                && !new File(root, "original/extracted/SLUS_206.07").isFile()) {
            status.setText("Espaço insuficiente: libere pelo menos 3,5 GB e tente de novo.");
            return;
        }
        final ParcelFileDescriptor file;
        try {
            file = getContentResolver().openFileDescriptor(uri, "r");
        } catch (IOException | SecurityException e) {
            status.setText("Não foi possível abrir o arquivo: " + e.getMessage());
            return;
        }
        if (file == null) {
            status.setText("Não foi possível abrir o arquivo.");
            return;
        }
        importing = true;
        showImporting();
        final String target = root.getPath();
        final int fd = file.detachFd();
        new Thread(() -> {
            System.loadLibrary("DisneyImport");
            final String error = importDisc(fd, target);
            runOnUiThread(() -> finishImport(error));
        }, "disc-import").start();
    }

    private void finishImport(String error) {
        importing = false;
        SetupActivity screen = current;
        if (screen == null) return;
        screen.getWindow().clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        if (error == null) {
            screen.showOptions();
            return;
        }
        screen.progress.setVisibility(View.INVISIBLE);
        screen.choose.setVisibility(View.VISIBLE);
        screen.status.setText(error);
    }

    /** Called from native code on the import thread. */
    @SuppressWarnings("unused")
    private void onImportProgress(int step, int percent) {
        runOnUiThread(() -> {
            SetupActivity screen = current;
            if (screen == null || screen.progress == null) return;
            screen.progress.setProgress(percent);
            screen.status.setText(STEPS[step] + " (" + (step + 1) + " de " + STEPS.length + "): " + percent
                    + "%\nMantenha o app aberto.");
        });
    }

    private native String importDisc(int fd, String root);
}
