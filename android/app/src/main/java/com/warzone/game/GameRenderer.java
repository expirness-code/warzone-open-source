package com.warzone.game;

import android.content.Context;
import android.opengl.GLES20;
import android.opengl.GLSurfaceView;
import android.opengl.Matrix;

import org.json.JSONArray;
import org.json.JSONObject;

import java.io.File;
import java.nio.ByteBuffer;
import java.nio.ByteOrder;
import java.nio.FloatBuffer;
import java.nio.ShortBuffer;

import javax.microedition.khronos.egl.EGLConfig;
import javax.microedition.khronos.opengles.GL10;

public class GameRenderer implements GLSurfaceView.Renderer {
    public interface ScoreListener {
        void onScoreChanged(int score, int remaining, boolean finished, int wanted);
    }

    private static final String VERTEX_SHADER =
            "attribute vec3 aPosition;\n" +
            "uniform mat4 uMVPMatrix;\n" +
            "uniform vec3 uColor;\n" +
            "varying vec3 vColor;\n" +
            "void main() {\n" +
            "    vColor = uColor;\n" +
            "    gl_Position = uMVPMatrix * vec4(aPosition, 1.0);\n" +
            "}\n";

    private static final String FRAGMENT_SHADER =
            "precision mediump float;\n" +
            "varying vec3 vColor;\n" +
            "void main() {\n" +
            "    gl_FragColor = vec4(vColor, 1.0);\n" +
            "}\n";

    private static final String SKY_VERTEX_SHADER =
            "attribute vec2 aPosition;\n" +
            "void main() {\n" +
            "    gl_Position = vec4(aPosition, 0.0, 1.0);\n" +
            "}\n";

    private static final String SKY_FRAGMENT_SHADER =
            "precision mediump float;\n" +
            "void main() {\n" +
            "    gl_FragColor = vec4(0.5, 0.7, 1.0, 1.0);\n" +
            "}\n";

    private final ScoreListener listener;
    private float[][] cubePositions;
    private float[][] cubeColors;
    private boolean[] collected;
    private float[] modelVertices;
    private short[] modelIndices;
    private final float[][] npcBases = {
            {4.0f, 0.0f},
            {-4.0f, 0.0f},
            {0.0f, -3.0f},
    };
    private final float[][] npcColors = {
            {0.8f, 0.2f, 0.2f},
            {0.2f, 0.4f, 0.8f},
            {0.8f, 0.8f, 0.2f},
    };
    private final float[][] npcCarBases = {
            {-4.0f, -2.0f},
            {4.0f, 2.0f},
            {0.0f, -4.0f},
    };
    private final float[] npcCarX = new float[3];
    private final float[] npcCarZ = new float[3];
    private final boolean[] npcCarActive = {true, true, true};
    private final float[] projectionMatrix = new float[16];
    private final float[] viewMatrix = new float[16];
    private final float[] viewProjectionMatrix = new float[16];
    private final float[] modelMatrix = new float[16];
    private final float[] mvpMatrix = new float[16];

    private FloatBuffer positionBuffer;
    private ShortBuffer indexBuffer;
    private FloatBuffer skyBuffer;
    private FloatBuffer characterBuffer;
    private ShortBuffer characterIndexBuffer;
    private int characterIndexCount;
    private int worldProgram;
    private int skyProgram;
    private int positionHandle;
    private int colorHandle;
    private int mvpHandle;
    private int skyPositionHandle;
    private float cameraX = 0.0f;
    private float cameraY = 1.0f;
    private float cameraZ = 5.0f;
    private float yaw = 0.0f;
    private float moveForward = 0.0f;
    private float moveRight = 0.0f;
    private float velocityX = 0.0f;
    private float velocityZ = 0.0f;
    private float walkPhase = 0.0f;
    private float rotation = 0.0f;
    private float npcTime = 0.0f;
    private float fov = 60.0f;
    private float aspectRatio = 16.0f / 9.0f;
    private long lastFrameTimeNanos = 0L;
    private int score = 0;
    private int remaining = 5;
    private int wanted = 0;
    private boolean inCar = false;
    private float carX = 1.5f;
    private float carZ = 5.0f;
    private float carAngle = 0.0f;
    private float carSpeed = 0.0f;

    public GameRenderer(Context context, ScoreListener listener) {
        this.listener = listener;
        loadAssets(context);
        resetGame();
    }

    private void loadAssets(Context context) {
        try {
            AssetCache cache = new AssetCache(context);
            JSONObject mapping = new JSONObject(cache.readText("mapping.json"));
            JSONObject model = new JSONObject(cache.readText(mapping.getString("model")));

            JSONArray vertices = model.getJSONArray("vertices");
            modelVertices = new float[vertices.length()];
            for (int i = 0; i < vertices.length(); ++i) {
                modelVertices[i] = (float) vertices.getDouble(i);
            }

            JSONArray indices = model.getJSONArray("indices");
            modelIndices = new short[indices.length()];
            for (int i = 0; i < indices.length(); ++i) {
                modelIndices[i] = (short) indices.getInt(i);
            }

            JSONArray entities = mapping.getJSONArray("entities");
            cubePositions = new float[entities.length()][3];
            cubeColors = new float[entities.length()][3];
            for (int i = 0; i < entities.length(); ++i) {
                JSONObject entity = entities.getJSONObject(i);
                JSONArray position = entity.getJSONArray("position");
                JSONArray color = entity.getJSONArray("color");
                for (int j = 0; j < 3; ++j) {
                    cubePositions[i][j] = (float) position.getDouble(j);
                    cubeColors[i][j] = (float) color.getDouble(j);
                }
            }
            collected = new boolean[cubePositions.length];

            File glbFile = cache.getCachedFile("character.glb");
            GltfLoader.ModelData character = GltfLoader.load(glbFile);
            characterBuffer = ByteBuffer.allocateDirect(character.vertices.length * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
            characterBuffer.put(character.vertices);
            characterBuffer.position(0);
            characterIndexBuffer = ByteBuffer.allocateDirect(character.indices.length * 2).order(ByteOrder.nativeOrder()).asShortBuffer();
            characterIndexBuffer.put(character.indices);
            characterIndexBuffer.position(0);
            characterIndexCount = character.indices.length;
        } catch (Exception error) {
            throw new RuntimeException("Cannot load cached assets", error);
        }
    }

    public synchronized void setMoveInput(float forward, float right) {
        moveForward = forward;
        moveRight = right;
    }

    public synchronized void rotateCamera(float deltaYaw) {
        if (!inCar) {
            yaw += deltaYaw;
        }
    }

    public synchronized void adjustFov(float delta) {
        fov = clamp(fov + delta, 30.0f, 90.0f);
        updateProjection();
    }

    public synchronized float getFov() {
        return fov;
    }

    public synchronized void toggleCar() {
        if (!inCar) {
            float dx = cameraX - carX;
            float dz = cameraZ - carZ;
            if (dx * dx + dz * dz <= 4.0f) {
                inCar = true;
                carAngle = yaw;
                carSpeed = 0.0f;
            }
        } else {
            inCar = false;
            cameraX = carX + 1.0f;
            cameraZ = carZ;
            yaw = carAngle;
            carSpeed = 0.0f;
            velocityX = 0.0f;
            velocityZ = 0.0f;
        }
    }

    public synchronized void resetGame() {
        for (int i = 0; i < collected.length; ++i) {
            collected[i] = false;
        }
        for (int i = 0; i < npcCarBases.length; ++i) {
            npcCarX[i] = npcCarBases[i][0];
            npcCarZ[i] = npcCarBases[i][1];
            npcCarActive[i] = true;
        }
        cameraX = 0.0f;
        cameraY = 1.0f;
        cameraZ = 5.0f;
        yaw = 0.0f;
        moveForward = 0.0f;
        moveRight = 0.0f;
        velocityX = 0.0f;
        velocityZ = 0.0f;
        walkPhase = 0.0f;
        npcTime = 0.0f;
        lastFrameTimeNanos = 0L;
        score = 0;
        remaining = cubePositions.length;
        wanted = 0;
        inCar = false;
        carX = 1.5f;
        carZ = 5.0f;
        carAngle = 0.0f;
        carSpeed = 0.0f;
        notifyScoreChanged();
    }

    @Override
    public void onSurfaceCreated(GL10 gl, EGLConfig config) {
        worldProgram = createProgram(VERTEX_SHADER, FRAGMENT_SHADER);
        positionHandle = GLES20.glGetAttribLocation(worldProgram, "aPosition");
        colorHandle = GLES20.glGetUniformLocation(worldProgram, "uColor");
        mvpHandle = GLES20.glGetUniformLocation(worldProgram, "uMVPMatrix");
        skyProgram = createProgram(SKY_VERTEX_SHADER, SKY_FRAGMENT_SHADER);
        skyPositionHandle = GLES20.glGetAttribLocation(skyProgram, "aPosition");
        createBuffers();
        createSkyBuffer();
        updateProjection();
        GLES20.glEnable(GLES20.GL_DEPTH_TEST);
        GLES20.glClearColor(0.5f, 0.7f, 1.0f, 1.0f);
    }

    @Override
    public void onSurfaceChanged(GL10 gl, int width, int height) {
        GLES20.glViewport(0, 0, width, height);
        aspectRatio = (float) width / (float) height;
        updateProjection();
    }

    @Override
    public synchronized void onDrawFrame(GL10 gl) {
        GLES20.glDepthMask(true);
        GLES20.glClear(GLES20.GL_COLOR_BUFFER_BIT | GLES20.GL_DEPTH_BUFFER_BIT);
        long now = System.nanoTime();
        float deltaTime = lastFrameTimeNanos == 0L ? 0.016f : (now - lastFrameTimeNanos) / 1_000_000_000.0f;
        lastFrameTimeNanos = now;
        if (deltaTime > 0.1f) {
            deltaTime = 0.1f;
        }

        updateMovement(deltaTime);
        updateNpcs(deltaTime);
        updateCollection();
        rotation += deltaTime * 30.0f;
        if (rotation >= 360.0f) {
            rotation -= 360.0f;
        }

        drawSky();
        GLES20.glEnable(GLES20.GL_DEPTH_TEST);
        GLES20.glUseProgram(worldProgram);
        bindCubeBuffers();

        if (inCar) {
            float renderX = carX - (float) Math.sin(carAngle) * 6.0f;
            float renderZ = carZ + (float) Math.cos(carAngle) * 6.0f;
            Matrix.setLookAtM(viewMatrix, 0, renderX, 3.0f, renderZ, carX, 1.0f, carZ, 0.0f, 1.0f, 0.0f);
        } else {
            float renderX = cameraX - (float) Math.sin(yaw) * 4.0f;
            float renderZ = cameraZ + (float) Math.cos(yaw) * 4.0f;
            Matrix.setLookAtM(viewMatrix, 0, renderX, 2.5f, renderZ, cameraX, 1.2f, cameraZ, 0.0f, 1.0f, 0.0f);
        }
        Matrix.multiplyMM(viewProjectionMatrix, 0, projectionMatrix, 0, viewMatrix, 0);

        drawWorld();
        bindCharacterBuffers();
        drawCharacters();
        bindCubeBuffers();
        drawCars();
        drawCollectibles();
    }

    private void updateProjection() {
        Matrix.perspectiveM(projectionMatrix, 0, fov, aspectRatio, 0.1f, 100.0f);
    }

    private void updateMovement(float deltaTime) {
        if (inCar) {
            updateCar(deltaTime);
            return;
        }

        float forwardX = (float) Math.sin(yaw);
        float forwardZ = -(float) Math.cos(yaw);
        float rightX = (float) Math.cos(yaw);
        float rightZ = (float) Math.sin(yaw);
        float targetVelocityX = (forwardX * moveForward + rightX * moveRight) * 3.0f;
        float targetVelocityZ = (forwardZ * moveForward + rightZ * moveRight) * 3.0f;
        float smoothing = 1.0f - (float) Math.exp(-10.0f * deltaTime);
        velocityX += (targetVelocityX - velocityX) * smoothing;
        velocityZ += (targetVelocityZ - velocityZ) * smoothing;

        float newX = clamp(cameraX + velocityX * deltaTime, -8.0f, 8.0f);
        float newZ = clamp(cameraZ + velocityZ * deltaTime, -8.0f, 8.0f);
        newX = resolveCollisions(newX, newZ, true);
        newZ = resolveCollisions(newX, newZ, false);
        cameraX = newX;
        cameraZ = newZ;

        float speed = (float) Math.sqrt(velocityX * velocityX + velocityZ * velocityZ);
        if (speed > 0.1f) {
            walkPhase += deltaTime * 10.0f * speed / 3.0f;
            cameraY = 1.0f + (float) Math.sin(walkPhase) * 0.05f * (speed / 3.0f);
        } else {
            cameraY = 1.0f;
        }
    }

    private void updateCar(float deltaTime) {
        float targetSpeed = moveForward * 8.0f;
        carSpeed += (targetSpeed - carSpeed) * (1.0f - (float) Math.exp(-3.0f * deltaTime));
        float steering = moveRight * deltaTime * (1.5f + Math.abs(carSpeed) * 0.1f);
        if (carSpeed < 0.0f) {
            steering = -steering;
        }
        carAngle += steering;
        carX = clamp(carX + (float) Math.sin(carAngle) * carSpeed * deltaTime, -8.0f, 8.0f);
        carZ = clamp(carZ - (float) Math.cos(carAngle) * carSpeed * deltaTime, -8.0f, 8.0f);
        cameraX = carX;
        cameraZ = carZ;
        yaw = carAngle;

        for (int i = 0; i < npcCarActive.length; ++i) {
            if (!npcCarActive[i]) {
                continue;
            }
            float dx = carX - npcCarX[i];
            float dz = carZ - npcCarZ[i];
            if (dx * dx + dz * dz < 2.0f && Math.abs(carSpeed) > 2.0f) {
                npcCarActive[i] = false;
                ++wanted;
                notifyScoreChanged();
            }
        }
    }

    private float resolveCollisions(float x, float z, boolean useX) {
        float[] obstacleX = {-5.0f, 5.0f, -5.0f, 5.0f, -5.0f, 5.0f, 0.0f, 0.0f};
        float[] obstacleZ = {-5.0f, -5.0f, 5.0f, 5.0f, 0.0f, 0.0f, -5.0f, 5.0f};
        float result = useX ? x : z;
        for (int i = 0; i < obstacleX.length; ++i) {
            float dx = x - obstacleX[i];
            float dz = z - obstacleZ[i];
            float distanceSquared = dx * dx + dz * dz;
            if (distanceSquared < 1.5f) {
                float distance = (float) Math.sqrt(Math.max(distanceSquared, 0.0001f));
                float push = (1.2f - distance) / distance;
                if (useX) {
                    result = x + dx * push;
                } else {
                    result = z + dz * push;
                }
            }
        }
        return clamp(result, -8.0f, 8.0f);
    }

    private void updateNpcs(float deltaTime) {
        npcTime += deltaTime;
        for (int i = 0; i < npcCarBases.length; ++i) {
            npcCarX[i] = npcCarBases[i][0] + (float) Math.sin(npcTime * 0.5f + i) * 2.0f;
            npcCarZ[i] = npcCarBases[i][1] + (float) Math.cos(npcTime * 0.4f + i) * 2.0f;
        }
    }

    private void updateCollection() {
        float radius = inCar ? 4.0f : 1.0f;
        for (int i = 0; i < cubePositions.length; ++i) {
            if (collected[i]) {
                continue;
            }
            float dx = cubePositions[i][0] - cameraX;
            float dy = cubePositions[i][1] - cameraY;
            float dz = cubePositions[i][2] - cameraZ;
            if (dx * dx + dy * dy + dz * dz < radius) {
                collected[i] = true;
                ++score;
                --remaining;
                notifyScoreChanged();
            }
        }
    }

    private void bindCubeBuffers() {
        positionBuffer.position(0);
        indexBuffer.position(0);
        GLES20.glEnableVertexAttribArray(positionHandle);
        GLES20.glVertexAttribPointer(positionHandle, 3, GLES20.GL_FLOAT, false, 0, positionBuffer);
    }

    private void bindCharacterBuffers() {
        characterBuffer.position(0);
        characterIndexBuffer.position(0);
        GLES20.glEnableVertexAttribArray(positionHandle);
        GLES20.glVertexAttribPointer(positionHandle, 3, GLES20.GL_FLOAT, false, 0, characterBuffer);
    }

    private void drawSky() {
        GLES20.glDisable(GLES20.GL_DEPTH_TEST);
        GLES20.glDepthMask(false);
        GLES20.glUseProgram(skyProgram);
        skyBuffer.position(0);
        GLES20.glEnableVertexAttribArray(skyPositionHandle);
        GLES20.glVertexAttribPointer(skyPositionHandle, 2, GLES20.GL_FLOAT, false, 0, skyBuffer);
        GLES20.glDrawArrays(GLES20.GL_TRIANGLE_STRIP, 0, 4);
        GLES20.glDisableVertexAttribArray(skyPositionHandle);
        GLES20.glDepthMask(true);
    }

    private void drawWorld() {
        drawCube(0.0f, -0.1f, 0.0f, 20.0f, 0.2f, 20.0f, 0.0f, 0.3f, 0.35f, 0.3f);
        for (int i = -6; i <= 6; i += 4) {
            drawCube(i, 0.01f, 0.0f, 1.0f, 0.02f, 16.0f, 0.0f, 0.15f, 0.15f, 0.15f);
            drawCube(0.0f, 0.01f, i, 16.0f, 0.02f, 1.0f, 0.0f, 0.15f, 0.15f, 0.15f);
        }

        float[][] buildings = {
                {-5.0f, -5.0f, 2.0f, 3.0f, 0.5f, 0.5f, 0.6f},
                {5.0f, -5.0f, 2.0f, 4.0f, 0.6f, 0.5f, 0.4f},
                {-5.0f, 5.0f, 2.0f, 2.5f, 0.4f, 0.5f, 0.6f},
                {5.0f, 5.0f, 2.0f, 3.5f, 0.5f, 0.5f, 0.5f},
                {-5.0f, 0.0f, 1.5f, 2.0f, 0.6f, 0.6f, 0.6f},
                {5.0f, 0.0f, 1.5f, 3.0f, 0.4f, 0.6f, 0.5f},
        };
        for (float[] building : buildings) {
            drawCube(
                    building[0], building[3] * 0.5f, building[1],
                    building[2], building[3], building[2], 0.0f,
                    building[4], building[5], building[6]);
        }
    }

    private void drawCharacters() {
        if (!inCar) {
            drawCharacter(cameraX, cameraZ, 0.2f, 0.4f, 1.0f, walkPhase, (float) Math.toDegrees(yaw));
        }
        for (int i = 0; i < npcBases.length; ++i) {
            float phase = npcTime * 2.0f + i * 1.7f;
            float x = npcBases[i][0] + (float) Math.sin(npcTime * 0.4f + i) * 1.2f;
            float z = npcBases[i][1] + (float) Math.cos(npcTime * 0.3f + i * 1.3f) * 1.2f;
            drawCharacter(x, z, npcColors[i][0], npcColors[i][1], npcColors[i][2], phase, rotation * 0.5f);
        }
    }

    private void drawCharacter(float x, float z, float r, float g, float b, float phase, float angle) {
        float bob = (float) Math.sin(phase * 2.0f) * 0.05f;
        Matrix.setIdentityM(modelMatrix, 0);
        Matrix.translateM(modelMatrix, 0, x, bob, z);
        Matrix.rotateM(modelMatrix, 0, angle, 0.0f, 1.0f, 0.0f);
        Matrix.multiplyMM(mvpMatrix, 0, viewProjectionMatrix, 0, modelMatrix, 0);
        GLES20.glUniformMatrix4fv(mvpHandle, 1, false, mvpMatrix, 0);
        GLES20.glUniform3f(colorHandle, r, g, b);
        characterBuffer.position(0);
        characterIndexBuffer.position(0);
        GLES20.glDrawElements(GLES20.GL_TRIANGLES, characterIndexCount, GLES20.GL_UNSIGNED_SHORT, characterIndexBuffer);
    }

    private void drawCars() {
        float carColor = inCar ? 0.8f : 0.2f;
        drawCar(carX, carZ, carAngle, carColor, 0.2f, 0.2f);
        float[][] colors = {
                {0.6f, 0.6f, 0.6f},
                {0.8f, 0.4f, 0.2f},
                {0.2f, 0.4f, 0.8f},
        };
        for (int i = 0; i < npcCarActive.length; ++i) {
            if (npcCarActive[i]) {
                drawCar(npcCarX[i], npcCarZ[i], npcTime * 30.0f + i * 90.0f, colors[i][0], colors[i][1], colors[i][2]);
            }
        }
    }

    private void drawCar(float x, float z, float angle, float r, float g, float b) {
        drawCube(x, 0.5f, z, 2.0f, 0.5f, 1.0f, angle, r, g, b);
        drawCube(x, 1.0f, z, 1.0f, 0.4f, 0.8f, angle, 0.2f, 0.2f, 0.3f);
        float radians = (float) Math.toRadians(angle);
        float c = (float) Math.cos(radians);
        float s = (float) Math.sin(radians);
        float[][] wheels = {
                {-0.7f, -0.4f},
                {0.7f, -0.4f},
                {-0.7f, 0.4f},
                {0.7f, 0.4f},
        };
        for (float[] wheel : wheels) {
            float wx = x + wheel[0] * c + wheel[1] * s;
            float wz = z - wheel[0] * s + wheel[1] * c;
            drawCube(wx, 0.25f, wz, 0.4f, 0.4f, 0.2f, angle, 0.1f, 0.1f, 0.1f);
        }
    }

    private void drawCollectibles() {
        for (int i = 0; i < cubePositions.length; ++i) {
            if (!collected[i]) {
                drawCube(
                        cubePositions[i][0], cubePositions[i][1], cubePositions[i][2],
                        0.6f, 0.6f, 0.6f, rotation,
                        cubeColors[i][0], cubeColors[i][1], cubeColors[i][2]);
            }
        }
    }

    private void drawCube(
            float x, float y, float z,
            float sx, float sy, float sz,
            float angle,
            float r, float g, float b) {
        Matrix.setIdentityM(modelMatrix, 0);
        Matrix.translateM(modelMatrix, 0, x, y, z);
        Matrix.rotateM(modelMatrix, 0, angle, 0.0f, 1.0f, 0.0f);
        Matrix.scaleM(modelMatrix, 0, sx, sy, sz);
        Matrix.multiplyMM(mvpMatrix, 0, viewProjectionMatrix, 0, modelMatrix, 0);
        GLES20.glUniformMatrix4fv(mvpHandle, 1, false, mvpMatrix, 0);
        GLES20.glUniform3f(colorHandle, r, g, b);
        GLES20.glDrawElements(GLES20.GL_TRIANGLES, modelIndices.length, GLES20.GL_UNSIGNED_SHORT, indexBuffer);
    }

    private void notifyScoreChanged() {
        if (listener != null) {
            listener.onScoreChanged(score, remaining, remaining == 0, wanted);
        }
    }

    private static float clamp(float value, float min, float max) {
        return Math.max(min, Math.min(max, value));
    }

    private void createBuffers() {
        positionBuffer = ByteBuffer.allocateDirect(modelVertices.length * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
        positionBuffer.put(modelVertices);
        positionBuffer.position(0);
        indexBuffer = ByteBuffer.allocateDirect(modelIndices.length * 2).order(ByteOrder.nativeOrder()).asShortBuffer();
        indexBuffer.put(modelIndices);
        indexBuffer.position(0);
    }

    private void createSkyBuffer() {
        float[] skyPositions = {
                -1.0f, -1.0f,
                1.0f, -1.0f,
                -1.0f, 1.0f,
                1.0f, 1.0f,
        };
        skyBuffer = ByteBuffer.allocateDirect(skyPositions.length * 4).order(ByteOrder.nativeOrder()).asFloatBuffer();
        skyBuffer.put(skyPositions);
        skyBuffer.position(0);
    }

    private static int createProgram(String vertexSource, String fragmentSource) {
        int vertexShader = loadShader(GLES20.GL_VERTEX_SHADER, vertexSource);
        int fragmentShader = loadShader(GLES20.GL_FRAGMENT_SHADER, fragmentSource);
        int program = GLES20.glCreateProgram();
        GLES20.glAttachShader(program, vertexShader);
        GLES20.glAttachShader(program, fragmentShader);
        GLES20.glLinkProgram(program);
        int[] linkStatus = new int[1];
        GLES20.glGetProgramiv(program, GLES20.GL_LINK_STATUS, linkStatus, 0);
        GLES20.glDeleteShader(vertexShader);
        GLES20.glDeleteShader(fragmentShader);
        if (linkStatus[0] == 0) {
            String log = GLES20.glGetProgramInfoLog(program);
            GLES20.glDeleteProgram(program);
            throw new RuntimeException("OpenGL ES link failed: " + log);
        }
        return program;
    }

    private static int loadShader(int type, String source) {
        int shader = GLES20.glCreateShader(type);
        GLES20.glShaderSource(shader, source);
        GLES20.glCompileShader(shader);
        int[] compiled = new int[1];
        GLES20.glGetShaderiv(shader, GLES20.GL_COMPILE_STATUS, compiled, 0);
        if (compiled[0] == 0) {
            String log = GLES20.glGetShaderInfoLog(shader);
            GLES20.glDeleteShader(shader);
            throw new RuntimeException("OpenGL ES shader failed: " + log);
        }
        return shader;
    }
}
