package window;

import android.app.NativeActivity;
import android.content.Intent;
import android.content.pm.PackageManager;
import android.os.Bundle;
import android.util.Log;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;

public final class WindowActivity extends NativeActivity {
    @Override protected void onCreate(Bundle state) {
        try {
            long updated = getPackageManager().getPackageInfo(getPackageName(), 0).lastUpdateTime;
            File directory = new File(getFilesDir(), "assets");
            Files.createDirectories(directory.toPath());
            for (String name : new String[]{"textures.pack", "models.pack"}) {
                File pack = new File(directory, name);
                if (pack.isFile() && pack.lastModified() >= updated) continue;
                File temporary = new File(directory, name + ".tmp");
                try (InputStream input = getAssets().open(name)) {
                    Files.copy(input, temporary.toPath(), StandardCopyOption.REPLACE_EXISTING);
                    Files.move(temporary.toPath(), pack.toPath(), StandardCopyOption.ATOMIC_MOVE);
                }
            }
        } catch (IOException | PackageManager.NameNotFoundException error) {
            Log.e("HousePlanner", "Could not install rendering assets", error);
        }
        super.onCreate(state);
    }

    @Override protected void onActivityResult(int request, int result, Intent data) {
        if (result == RESULT_OK && data != null) setIntent(data);
    }

    @Override protected void onNewIntent(Intent intent) {
        setIntent(intent);
    }
}
