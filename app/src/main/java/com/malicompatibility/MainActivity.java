package com.malicompatibility;

import android.app.Activity;
import android.os.Bundle;
import android.widget.TextView;
import android.widget.ScrollView;
public class MainActivity extends Activity {

    static {
        System.loadLibrary("mali_diagnostics");
    }

    public native String getGpuInfo();

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);

        TextView textView = new TextView(this);
        textView.setTextSize(18);
        textView.setPadding(32, 32, 32, 32);

        try {
            textView.setText(getGpuInfo());
        } catch (Exception e) {
            textView.setText("GPU detection error: " + e.getMessage());
        }

        ScrollView scrollView = new ScrollView(this);
scrollView.addView(textView);
setContentView(scrollView);

  }
}
