package com.warzone.game;

import android.app.Activity;
import android.graphics.Color;
import android.opengl.GLSurfaceView;
import android.os.Bundle;
import android.view.Gravity;
import android.view.View;
import android.widget.Button;
import android.widget.FrameLayout;
import android.widget.LinearLayout;
import android.widget.TextView;

public class MainActivity extends Activity {
    private GLSurfaceView glSurfaceView;
    private GameRenderer renderer;

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        FrameLayout layout = new FrameLayout(this);

        final TextView scoreView = new TextView(this);
        scoreView.setTextColor(Color.WHITE);
        scoreView.setTextSize(20);
        scoreView.setBackgroundColor(Color.argb(128, 0, 0, 0));
        FrameLayout.LayoutParams scoreParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.WRAP_CONTENT,
                FrameLayout.LayoutParams.WRAP_CONTENT);
        scoreParams.gravity = Gravity.TOP | Gravity.LEFT;
        scoreParams.setMargins(16, 16, 0, 0);
        scoreView.setLayoutParams(scoreParams);

        renderer = new GameRenderer(new GameRenderer.ScoreListener() {
            @Override
            public void onScoreChanged(int score, int remaining, boolean finished) {
                runOnUiThread(() -> scoreView.setText(
                        "Score: " + score + " | Left: " + remaining + (finished ? " | YOU WIN" : "")));
            }
        });

        glSurfaceView = new GLSurfaceView(this);
        glSurfaceView.setEGLContextClientVersion(2);
        glSurfaceView.setRenderer(renderer);
        glSurfaceView.setRenderMode(GLSurfaceView.RENDERMODE_CONTINUOUSLY);
        layout.addView(glSurfaceView, new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.MATCH_PARENT));
        layout.addView(scoreView);

        LinearLayout controls = new LinearLayout(this);
        controls.setOrientation(LinearLayout.HORIZONTAL);
        controls.setGravity(Gravity.CENTER);
        controls.addView(createButton("←", v -> renderer.movePlayer(-0.5f, 0.0f)));
        controls.addView(createButton("↑", v -> renderer.movePlayer(0.0f, -0.5f)));
        controls.addView(createButton("↓", v -> renderer.movePlayer(0.0f, 0.5f)));
        controls.addView(createButton("→", v -> renderer.movePlayer(0.5f, 0.0f)));
        controls.addView(createButton("↻", v -> renderer.resetGame()));

        FrameLayout.LayoutParams controlsParams = new FrameLayout.LayoutParams(
                FrameLayout.LayoutParams.MATCH_PARENT,
                FrameLayout.LayoutParams.WRAP_CONTENT,
                Gravity.BOTTOM);
        layout.addView(controls, controlsParams);
        setContentView(layout);
    }

    private Button createButton(String text, View.OnClickListener listener) {
        Button button = new Button(this);
        button.setText(text);
        button.setTextSize(18);
        button.setOnClickListener(listener);
        button.setLayoutParams(new LinearLayout.LayoutParams(
                0,
                LinearLayout.LayoutParams.WRAP_CONTENT,
                1.0f));
        return button;
    }

    @Override
    protected void onResume() {
        super.onResume();
        if (glSurfaceView != null) {
            glSurfaceView.onResume();
        }
    }

    @Override
    protected void onPause() {
        super.onPause();
        if (glSurfaceView != null) {
            glSurfaceView.onPause();
        }
    }
}
