package cep.app;

import java.io.BufferedReader;
import java.io.BufferedWriter;
import java.io.IOException;
import java.io.InputStreamReader;
import java.io.OutputStreamWriter;
import java.nio.charset.StandardCharsets;
import java.util.List;
import java.util.concurrent.TimeUnit;
import java.util.function.Consumer;

import com.google.gson.Gson;
import com.google.gson.GsonBuilder;
import com.google.gson.JsonObject;
import com.google.gson.JsonParser;

import javafx.application.Platform;

// Starts the engine as a separate program and talks to it in JSON lines:
// commands go to its stdin, events come back on its stdout.
public class EngineBridge {

    // plain JSON, no \u003c style escapes, so the C++ engine can read it easily
    private static final Gson GSON = new GsonBuilder().disableHtmlEscaping().create();

    private final Process process;
    private final BufferedWriter toEngine;
    private volatile boolean stopping = false;

    public EngineBridge(List<String> command, Consumer<JsonObject> onEvent) throws IOException {
        ProcessBuilder pb = new ProcessBuilder(command);
        pb.redirectError(ProcessBuilder.Redirect.INHERIT);   // engine logs show in this terminal
        process = pb.start();
        toEngine = new BufferedWriter(new OutputStreamWriter(process.getOutputStream(), StandardCharsets.UTF_8));

        Thread reader = new Thread(() -> readEvents(onEvent), "engine-reader");
        reader.setDaemon(true);
        reader.start();
    }

    // runs on its own thread; hands each event to the JavaFX thread
    private void readEvents(Consumer<JsonObject> onEvent) {
        try (BufferedReader in = new BufferedReader(
                new InputStreamReader(process.getInputStream(), StandardCharsets.UTF_8))) {
            String line;
            while ((line = in.readLine()) != null) {
                if (line.isBlank())
                    continue;
                try {
                    JsonObject event = JsonParser.parseString(line).getAsJsonObject();
                    Platform.runLater(() -> onEvent.accept(event));
                } catch (RuntimeException e) {
                    System.err.println("bad line from engine: " + line);
                }
            }
        } catch (IOException e) {
            // the engine closed its output
        }

        if (!stopping) {
            JsonObject event = new JsonObject();
            event.addProperty("event", "error");
            event.addProperty("text", "engine stopped");
            Platform.runLater(() -> onEvent.accept(event));
        }
    }

    public synchronized void send(JsonObject command) {
        try {
            toEngine.write(GSON.toJson(command));
            toEngine.write("\n");   // always \n, also on Windows
            toEngine.flush();
        } catch (IOException e) {
            System.err.println("cannot send to engine: " + e.getMessage());
        }
    }

    // ask the engine to quit; force it after 2 seconds
    public void stop() {
        stopping = true;
        JsonObject quit = new JsonObject();
        quit.addProperty("cmd", "quit");
        send(quit);
        try {
            if (!process.waitFor(2, TimeUnit.SECONDS))
                process.destroy();
        } catch (InterruptedException e) {
            process.destroy();
        }
    }
}