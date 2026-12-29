package com.robowaiter.app;

import android.Manifest;
import android.app.Activity;
import android.app.AlertDialog;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothSocket;
import android.content.pm.PackageManager;
import android.os.Build;
import android.os.Bundle;
import android.view.WindowManager;
import android.webkit.JavascriptInterface;
import android.webkit.WebView;
import org.json.JSONObject;
import java.io.BufferedReader;
import java.io.IOException;
import java.io.InputStreamReader;
import java.nio.charset.StandardCharsets;
import java.util.ArrayList;
import java.util.List;
import java.util.UUID;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;

@SuppressWarnings("MissingPermission")
public class MainActivity extends Activity {
    // Standard serial-port profile used by HC-05 / HC-06
    private static final UUID SPP = UUID.fromString("00001101-0000-1000-8000-00805F9B34FB");
    private final ExecutorService writer = Executors.newSingleThreadExecutor();
    private WebView web;
    private volatile BluetoothSocket socket;

    @Override
    protected void onCreate(Bundle state) {
        super.onCreate(state);
        getWindow().addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON);
        web = new WebView(this);
        web.getSettings().setJavaScriptEnabled(true);
        web.getSettings().setDomStorageEnabled(true);
        web.addJavascriptInterface(new Bridge(), "Android");
        web.loadUrl("file:///android_asset/index.html");
        setContentView(web);
    }

    private void emit(String type, String msg) {
        runOnUiThread(() -> web.evaluateJavascript(
                "window.onBt(" + JSONObject.quote(type) + "," + JSONObject.quote(msg) + ")", null));
    }

    private void pickDevice() {
        if (Build.VERSION.SDK_INT >= 31
                && checkSelfPermission(Manifest.permission.BLUETOOTH_CONNECT) != PackageManager.PERMISSION_GRANTED) {
            requestPermissions(new String[]{Manifest.permission.BLUETOOTH_CONNECT}, 1);
            return;
        }
        BluetoothAdapter adapter = BluetoothAdapter.getDefaultAdapter();
        if (adapter == null || !adapter.isEnabled()) {
            emit("status", "Turn on Bluetooth, then tap Bot Connect");
            return;
        }
        List<BluetoothDevice> devices = new ArrayList<>(adapter.getBondedDevices());
        if (devices.isEmpty()) {
            emit("status", "Pair the robot in phone Bluetooth settings first");
            return;
        }
        String[] names = new String[devices.size()];
        for (int i = 0; i < names.length; i++) names[i] = devices.get(i).getName();
        new AlertDialog.Builder(this)
                .setTitle("Select robot")
                .setItems(names, (d, i) -> open(devices.get(i), names[i]))
                .show();
    }

    @Override
    public void onRequestPermissionsResult(int code, String[] permissions, int[] results) {
        if (results.length > 0 && results[0] == PackageManager.PERMISSION_GRANTED) pickDevice();
        else emit("status", "Bluetooth permission is needed to connect");
    }

    private void open(BluetoothDevice device, String name) {
        emit("status", "Connecting to " + name + "...");
        new Thread(() -> {
            BluetoothSocket s = null;
            boolean linked = false;
            try {
                closeSocket();
                s = device.createRfcommSocketToServiceRecord(SPP);
                s.connect();
                socket = s;
                linked = true;
                emit("connected", name);
                BufferedReader in = new BufferedReader(
                        new InputStreamReader(s.getInputStream(), StandardCharsets.US_ASCII));
                String line;
                while ((line = in.readLine()) != null) emit("data", line);
                throw new IOException("closed");
            } catch (IOException e) {
                if (s != null && s == socket) {
                    closeSocket();
                    emit("disconnected", "link lost");
                } else if (!linked) {
                    try { if (s != null) s.close(); } catch (IOException ignored) { }
                    emit("status", "Could not connect to " + name);
                }
            }
        }).start();
    }

    private void closeSocket() {
        BluetoothSocket s = socket;
        socket = null;
        if (s != null) {
            try { s.close(); } catch (IOException ignored) { }
        }
    }

    private class Bridge {
        @JavascriptInterface
        public void connect() { runOnUiThread(MainActivity.this::pickDevice); }

        @JavascriptInterface
        public void send(String text) {
            writer.execute(() -> {
                BluetoothSocket s = socket;
                if (s == null) return;
                try {
                    s.getOutputStream().write(text.getBytes(StandardCharsets.US_ASCII));
                    s.getOutputStream().flush();
                } catch (IOException e) {
                    closeSocket();
                    emit("disconnected", "send failed");
                }
            });
        }

        @JavascriptInterface
        public void disconnect() {
            closeSocket();
            emit("disconnected", "by you");
        }
    }

    @Override
    public void onBackPressed() {
        web.evaluateJavascript("window.goBack()", handled -> {
            if (!"true".equals(handled)) finish();
        });
    }

    @Override
    protected void onDestroy() {
        closeSocket();
        writer.shutdown();
        super.onDestroy();
    }
}
