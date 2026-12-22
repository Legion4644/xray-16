package com.xray.cop;

import android.app.Activity;
import android.content.Intent;
import android.os.Bundle;
import android.view.View;
import android.widget.Button;

/**
 * Entry point of the X-Ray Android port.
 *
 * It shows a minimal launch screen and starts the game {@link XRayActivity}
 * when the player presses PLAY. This intercepts the flow that used to open the
 * engine directly, leaving room for the preparation bar / configuration in a
 * later phase.
 */
public class LauncherActivity extends Activity {
    private static final String TAG = "xray-launcher";

    @Override
    protected void onCreate(Bundle savedInstanceState) {
        super.onCreate(savedInstanceState);
        setContentView(R.layout.activity_launcher);

        Button playButton = findViewById(R.id.button_play);
        playButton.setOnClickListener(new View.OnClickListener() {
            @Override
            public void onClick(View view) {
                startGame();
            }
        });
    }

    private void startGame() {
        Intent intent = new Intent(this, XRayActivity.class);
        startActivity(intent);
    }
}
